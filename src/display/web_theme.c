/* SPDX-License-Identifier: MIT */
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zmk/event_manager.h>
#include <zmk/split/peripheral.h>
#include "themes/web_render.h"
#include "web_transfer.h"
#include "common/usage.h"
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
    atomic_set(&installed,active!=NULL); return 0;
}
SYS_INIT(load_panel,APPLICATION,70);
bool velvet_web_available(void) { return atomic_get(&installed)!=0; }
bool velvet_web_draw(uint8_t *p,struct cat_status s,unsigned tick) {
    k_mutex_lock(&panel_mutex,K_FOREVER);
    bool loaded=active!=NULL;
    if (loaded) vt_draw(p,active->data,s,tick);
    k_mutex_unlock(&panel_mutex); return loaded;
}
static struct vt_upload upload;
static atomic_t erasing_theme;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
BUILD_ASSERT(CONFIG_SOC_FLASH_NRF_PARTIAL_ERASE && CONFIG_SOC_FLASH_NRF_PARTIAL_ERASE_MS==2);
/* The patched NVMC driver calls this between erase slices with its flash
 * mutex held. Only this theme's inactive pages get the cooperative gate. */
int velvet_web_flash_slice(uint32_t address) {
    if (address<VT_BASE || address>=VT_END || !atomic_get(&erasing_theme)) return 0;
    k_sleep(K_MSEC(3));
    return velvet_web_idle(VT_SAVE_IDLE_MS)?0:-EBUSY;
}
#endif
static int commit_panel(struct vt_record *r) {
    if (active && active->size==r->size && !memcmp(active->data,r->data,r->size)) return VT_OK;
    if (!velvet_web_idle(VT_SAVE_IDLE_MS)) return VT_BUSY;
    const struct velvet_image_table *t=(const void *)VELVET_SELECTOR_META;
    if (t->magic!=VELVET_META_MAGIC || t->version!=1 || t->count!=2 ||
        t->image[0].base!=VELVET_SLOT_A_START || t->image[0].length>VT_BASE-VELVET_SLOT_A_START ||
        t->image[1].base!=VT_END) return VT_STORAGE;
    const struct device *flash=FIXED_PARTITION_DEVICE(velvet_dual_mode);
    const struct vt_record *dest=banks[active==banks[0]];
    off_t at=(off_t)(uintptr_t)dest;
    r->generation=active ? active->generation+1 : 1;
    if (!device_is_ready(flash)) return VT_STORAGE;
    atomic_set(&erasing_theme,1);
    int err=flash_erase(flash,at,VELVET_PAGE_SIZE);
    atomic_set(&erasing_theme,0);
    if (err) return err==-EBUSY?VT_BUSY:VT_STORAGE;
    const uint8_t *bytes=(const uint8_t *)r;
    /* Bounded aligned writes, with the signature last. Key events can run
     * between calls and stop a save without invalidating the active bank. */
    for (unsigned off=4; off<16+r->size; off+=32) {
        k_sleep(K_MSEC(3));
        if (!velvet_web_idle(VT_SAVE_IDLE_MS)) return VT_BUSY;
        unsigned n=MIN(32,16+r->size-off);
        if (flash_write(flash,at+off,bytes+off,n)) return VT_STORAGE;
    }
    if (memcmp((const uint8_t *)dest+4,bytes+4,12+r->size)) return VT_STORAGE;
    if (!velvet_web_idle(VT_SAVE_IDLE_MS)) return VT_BUSY;
    if (flash_write(flash,at,&r->magic,4) || !vt_valid(dest,VT_SIDE)) return VT_STORAGE;
    k_mutex_lock(&panel_mutex,K_FOREVER);
    active=dest; atomic_set(&installed,1);
    k_mutex_unlock(&panel_mutex); return VT_OK;
}
struct vt_request { uint8_t size,data[VT_HEADER+VT_CHUNK]; };
K_MSGQ_DEFINE(panel_requests,sizeof(struct vt_request),1,4);
int velvet_web_submit(const uint8_t *p,unsigned len) {
    if (len<VT_HEADER || len>VT_HEADER+VT_CHUNK || p[4]!=VT_SIDE || memcmp(p,"VT\1",3))
        return -EINVAL;
    struct vt_request request={.size=len};
    memcpy(request.data,p,len); velvet_web_touch();
    return k_msgq_put(&panel_requests,&request,K_NO_WAIT);
}
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB) || VT_SIDE == 0
static int receive_panel(const zmk_event_t *eh) {
    const struct zmk_relay_event_received *e=as_zmk_relay_event_received(eh);
    if (!e || e->source!=0 || !e->event_name || strcmp(e->event_name,VT_EVENT))
        return ZMK_EV_EVENT_BUBBLE;
    (void)velvet_web_submit(e->event_data,e->event_data_size);
    return ZMK_EV_EVENT_HANDLED;
}
ZMK_LISTENER(velvet_web_panel,receive_panel);
ZMK_SUBSCRIPTION(velvet_web_panel,zmk_relay_event_received);
void velvet_web_reply(const uint8_t *p) {
    struct zmk_split_transport_peripheral_event reply={
        .type=ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_RELAY_EVENT,
        .data.relay_event.header={.event_type_size=sizeof(VT_ACK)-1,.event_data_size=VT_REPLY}};
    strcpy(reply.data.relay_event.event_type,VT_ACK);
    memcpy(reply.data.relay_event.event_data,p,VT_REPLY);
    /* A dropped ACK is recovered by the sender repeating the same request. */
    (void)zmk_split_peripheral_report_event(&reply);
}
#endif
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
#include <esb.h>
extern void esb_link_send_relay_poll(void);
extern bool velvet_esb_connected(void);
#endif
static void panel_worker(void *a,void *b,void *c) {
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    struct vt_request r;
    for (;;) {
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
        k_timeout_t wait=velvet_web_transfer_active()?K_MSEC(VT_STEP_MS):K_FOREVER;
#else
        k_timeout_t wait=K_FOREVER;
#endif
        if (!k_msgq_get(&panel_requests,&r,wait)) {
            uint8_t out[VT_REPLY]={0}; memcpy(out,r.data,VT_HEADER);
            if(r.data[3]==US_OP && r.size==US_REQ){
                extern bool velvet_usage_piece(const uint8_t *,uint8_t *);
                memcpy(out,r.data+5,4);
                if(velvet_usage_piece(r.data,out+4))velvet_web_reply(out);
                continue;
            }
            if (!velvet_web_idle(r.data[3]==VT_COMMIT?VT_SAVE_IDLE_MS:VT_IDLE_MS)) out[11]=VT_BUSY;
#if IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT) && CONFIG_VELVET_DUAL_SLOT == 1
            else if (r.data[3]==VT_SELECT && r.size==VT_HEADER && active &&
                     active->crc==dash_debug_u32(r.data+5)) {
                extern int velvet_web_select(void);
                out[11]=velvet_web_select()?VT_SETTING:VT_OK;
            }
#endif
            else {
                out[11]=vt_stage(&upload,r.data,r.size,VT_SIDE);
                if (!out[11] && r.data[3]==VT_COMMIT) out[11]=commit_panel(&upload.record);
            }
            dash_debug_put32(out+12,active?active->crc:0);
            velvet_web_reply(out);
            if (r.data[3]==VT_COMMIT && out[11]==VT_OK) velvet_web_finish();
        }
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
        /* Extra ACK-fetch polls exist only during an upload. Never fill the
         * radio FIFO ahead of keys or keep polling after the browser leaves. */
        if (velvet_web_transfer_active() && velvet_web_idle(VT_IDLE_MS) &&
            velvet_esb_connected() && esb_is_idle()) esb_link_send_relay_poll();
#endif
    }
}
K_THREAD_DEFINE(velvet_web_worker,2048,panel_worker,NULL,NULL,NULL,
                K_LOWEST_APPLICATION_THREAD_PRIO,0,0);
