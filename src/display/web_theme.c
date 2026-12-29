/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zmk/event_manager.h>
#include "themes/web_render.h"
#include "../../velvet/dual/left_layout.h"

#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT)
#define VT_SIDE 0
#define VT_END VELVET_LEFT_SLOT_B_START
#else
#define VT_SIDE 1
#define VT_END VELVET_SLOT_B_START
#endif
#define VT_BASE (VT_END - 2 * VELVET_PAGE_SIZE)
BUILD_ASSERT(sizeof(struct vt_record)<=VELVET_PAGE_SIZE);
BUILD_ASSERT(CONFIG_FLASH_LOAD_OFFSET==VT_END ||
             CONFIG_FLASH_LOAD_OFFSET+CONFIG_FLASH_LOAD_SIZE<=VT_BASE);
static const struct vt_record *const banks[2]={
    (const void *)VT_BASE, (const void *)(VT_BASE+VELVET_PAGE_SIZE)
};
static const struct vt_record *active;
static K_MUTEX_DEFINE(panel_mutex);
static atomic_t installed;
static int load_panel(void) {
    active=vt_latest(banks[0],banks[1],VT_SIDE);
    atomic_set(&installed,active!=NULL);
    return 0;
}
SYS_INIT(load_panel,APPLICATION,70);

bool velvet_web_available(void) { return atomic_get(&installed)!=0; }
bool velvet_web_draw(uint8_t *p, struct cat_status s, unsigned tick) {
    k_mutex_lock(&panel_mutex,K_FOREVER);
    bool loaded=active!=NULL;
    if (loaded) vt_draw(p,active->data,s,tick);
    k_mutex_unlock(&panel_mutex);
    return loaded;
}

/* Only the two standalone images accept uploads. Nano mode reads the
 * same pages directly. The selector's CRC covers actual code, not padding. */
#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE) && !IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
BUILD_ASSERT(VT_HEADER+VT_CHUNK<=CONFIG_ZMK_SPLIT_RELAY_EVENT_DATA_LEN);
static struct vt_upload upload;
static int commit_panel(struct vt_record *r) {
    if (active && active->size==r->size && !memcmp(active->data,r->data,r->size)) return VT_OK;
    const struct velvet_image_table *t=(const void *)VELVET_SELECTOR_META;
    if (t->magic!=VELVET_META_MAGIC || t->version!=1 || t->count!=2 ||
        t->image[0].base!=VELVET_SLOT_A_START || t->image[0].length>VT_BASE-VELVET_SLOT_A_START ||
        t->image[1].base!=VT_END) return VT_STORAGE;
    const struct device *flash=FIXED_PARTITION_DEVICE(velvet_dual_mode);
    const struct vt_record *dest=banks[active==banks[0]];
    off_t at=(off_t)(uintptr_t)dest;
    r->generation=active ? active->generation+1 : 1;
    /* Aligned writes, signature last. No page rotation until read-back succeeds. */
    if (!device_is_ready(flash) || flash_erase(flash,at,VELVET_PAGE_SIZE) ||
        flash_write(flash,at+4,(const uint8_t *)r+4,12+r->size) ||
        memcmp((const uint8_t *)dest+4,(const uint8_t *)r+4,12+r->size) ||
        flash_write(flash,at,&r->magic,4) || !vt_valid(dest,VT_SIDE)) return VT_STORAGE;
    k_mutex_lock(&panel_mutex,K_FOREVER);
    active=dest;
    atomic_set(&installed,1);
    k_mutex_unlock(&panel_mutex);
    return VT_OK;
}
static void handle_panel(const uint8_t *p,unsigned len,uint8_t *out) {
    memcpy(out,p,VT_HEADER);
    int rc=vt_stage(&upload,p,len,VT_SIDE);
    if (!rc && p[3]==VT_COMMIT) rc=commit_panel(&upload.record);
    out[11]=rc;
    dash_debug_put32(out+12,active ? active->crc : 0);
}
#if VT_SIDE == 0
#include <zmk/split/peripheral.h>
static int receive_panel(const zmk_event_t *eh) {
    const struct zmk_relay_event_received *e=as_zmk_relay_event_received(eh);
    if (!e || e->source!=0 || !e->event_name || strcmp(e->event_name,VT_EVENT) ||
        e->event_data_size<VT_HEADER || e->event_data_size>VT_HEADER+VT_CHUNK)
        return ZMK_EV_EVENT_BUBBLE;
    struct zmk_split_transport_peripheral_event reply={
        .type=ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_RELAY_EVENT,
        .data.relay_event.header={.event_type_size=sizeof(VT_ACK)-1,.event_data_size=VT_REPLY}};
    strcpy(reply.data.relay_event.event_type,VT_ACK);
    handle_panel(e->event_data,e->event_data_size,reply.data.relay_event.event_data);
    (void)zmk_split_peripheral_report_event(&reply);
    return ZMK_EV_EVENT_HANDLED;
}
#else
#include <zmk/split/central.h>
#include <zmk/endpoints.h>
#include <zmk/usb.h>
static K_SEM_DEFINE(reply_ready,0,1);
static struct k_spinlock reply_lock;
static uint8_t expected[VT_HEADER], answer[VT_REPLY];
static bool waiting;
static int receive_panel(const zmk_event_t *eh) {
    const struct zmk_relay_event_received *e=as_zmk_relay_event_received(eh);
    if (!e || !e->event_name || strcmp(e->event_name,VT_ACK) || e->event_data_size!=VT_REPLY)
        return ZMK_EV_EVENT_BUBBLE;
    k_spinlock_key_t key=k_spin_lock(&reply_lock);
    if (waiting && !memcmp(e->event_data,expected,VT_HEADER)) {
        memcpy(answer,e->event_data,VT_REPLY);
        waiting=false;
        k_sem_give(&reply_ready);
    }
    k_spin_unlock(&reply_lock,key);
    return ZMK_EV_EVENT_HANDLED;
}
/* Studio dispatches sequentially on its own RPC thread. Wait only there,
 * never on either split workqueue or the display thread. */
void velvet_web_call(const uint8_t *p,unsigned len,uint8_t *out) {
    memcpy(out,p,VT_HEADER);
    out[11]=VT_INVALID;
    if (len>VT_HEADER+VT_CHUNK || p[4]>1 || p[3]>VT_SELECT) return;
    if (!zmk_usb_is_hid_ready() || zmk_endpoint_get_selected().transport!=ZMK_TRANSPORT_USB) {
        out[11]=VT_USB; return;
    }
    if (p[4]==VT_SIDE) {
        if (p[3]==VT_SELECT && len==VT_HEADER && active && active->crc==dash_debug_u32(p+5)) {
            extern int velvet_web_select(void);
            out[11]=velvet_web_select() ? VT_SETTING : VT_OK;
            dash_debug_put32(out+12,active->crc);
        } else handle_panel(p,len,out);
        return;
    }
    struct zmk_split_relay_event_payload ev={.header.event_type_size=sizeof(VT_EVENT)-1,
                                            .header.event_data_size=len};
    strcpy(ev.event_type,VT_EVENT); memcpy(ev.event_data,p,len);
    k_spinlock_key_t key=k_spin_lock(&reply_lock);
    k_sem_reset(&reply_ready);
    memcpy(expected,p,VT_HEADER); waiting=true;
    k_spin_unlock(&reply_lock,key);
    out[11]=VT_LINK;
    if (!zmk_split_central_send_relay_event(&ev) && !k_sem_take(&reply_ready,K_MSEC(1350)))
        memcpy(out,answer,VT_REPLY);
    key=k_spin_lock(&reply_lock); waiting=false; k_spin_unlock(&reply_lock,key);
}
#endif
ZMK_LISTENER(velvet_web_panel,receive_panel);
ZMK_SUBSCRIPTION(velvet_web_panel,zmk_relay_event_received);
#endif
