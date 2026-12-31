/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <zmk/event_manager.h>
#include <zmk/split/central.h>
#include <zmk/usb.h>
#include <zmk/endpoints.h>
#include "web_transfer.h"
#include "common/usage.h"
static K_SEM_DEFINE(reply_ready,0,1);
static struct k_spinlock reply_lock;
static uint8_t expected[VT_HEADER], answer[VT_REPLY];
static bool waiting, committed[2];
static uint32_t saved_crc[2], last_send;
static bool sent;
void velvet_web_reply(const uint8_t *p) {
    k_spinlock_key_t key=k_spin_lock(&reply_lock);
    if (waiting && (expected[3]==US_OP ? !memcmp(p,expected+5,4) : !memcmp(p,expected,VT_HEADER))) {
        memcpy(answer,p,VT_REPLY); waiting=false;
        k_sem_give(&reply_ready);
    }
    k_spin_unlock(&reply_lock,key);
}
static int receive_reply(const zmk_event_t *eh) {
    const struct zmk_relay_event_received *e=as_zmk_relay_event_received(eh);
    if (!e || !e->event_name || strcmp(e->event_name,VT_ACK) || e->event_data_size!=VT_REPLY)
        return ZMK_EV_EVENT_BUBBLE;
#if IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)
    if (e->source>1 || (e->event_data[0]==0xa7?(e->event_data[1]&1):e->event_data[4])!=e->source) return ZMK_EV_EVENT_HANDLED;
#else
    if (e->source!=0 || (e->event_data[0]==0xa7?(e->event_data[1]&1):e->event_data[4])!=0) return ZMK_EV_EVENT_HANDLED;
#endif
    velvet_web_reply(e->event_data);
    return ZMK_EV_EVENT_HANDLED;
}
ZMK_LISTENER(velvet_web_bridge,receive_reply);
ZMK_SUBSCRIPTION(velvet_web_bridge,zmk_relay_event_received);

/* Only one owner may stage panels. Never sleep on a Bluetooth callback. */
static K_MUTEX_DEFINE(transfer_lock);
static uint32_t owner;
static bool staged[2];
static void dispatch(const uint8_t *p,unsigned len,uint8_t *out) {
    if (p[3]==VT_PICK) {
        if (len!=VT_HEADER || p[4]!=1 || dash_debug_u32(p+5) || p[10]) return;
        if (!velvet_web_idle(VT_SAVE_IDLE_MS)) { out[11]=VT_BUSY; return; }
        extern int velvet_web_pick(uint8_t theme);
        out[11]=velvet_web_pick(p[9]);
        return;
    }
    velvet_web_touch();
    if (!velvet_web_idle(p[3]==VT_COMMIT?VT_SAVE_IDLE_MS:VT_IDLE_MS)) {
        out[11]=VT_BUSY; return;
    }
#if IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)
    if (p[3]==VT_SELECT) {
        if (len!=VT_HEADER || p[4]!=1 || !committed[0] || !committed[1] ||
            saved_crc[1]!=dash_debug_u32(p+5)) return;
        extern int velvet_web_select(void);
        out[11]=velvet_web_select()?VT_SETTING:VT_OK;
        dash_debug_put32(out+12,saved_crc[1]);
        if (!out[11]) velvet_web_finish();
        return;
    }
#endif
    uint32_t elapsed=k_uptime_get_32()-last_send;
    if (sent && elapsed<VT_STEP_MS) k_sleep(K_MSEC(VT_STEP_MS-elapsed));
    if (!velvet_web_idle(p[3]==VT_COMMIT?VT_SAVE_IDLE_MS:VT_IDLE_MS)) {
        out[11]=VT_BUSY; return;
    }
    k_spinlock_key_t key=k_spin_lock(&reply_lock);
    k_sem_reset(&reply_ready); memcpy(expected,p,VT_HEADER); waiting=true;
    k_spin_unlock(&reply_lock,key);
    int err;
#if !IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)
    if (p[4]==1) err=velvet_web_submit(p,len);
    else
#endif
    {
        struct zmk_split_relay_event_payload ev={.header.event_type_size=sizeof(VT_EVENT)-1,
                                                .header.event_data_size=len};
        strcpy(ev.event_type,VT_EVENT); memcpy(ev.event_data,p,len);
        err=zmk_split_central_send_relay_event(&ev);
    }
    last_send=k_uptime_get_32(); sent=true; out[11]=VT_LINK;
    if (!err && !k_sem_take(&reply_ready,K_MSEC(3200))) memcpy(out,answer,VT_REPLY);
    key=k_spin_lock(&reply_lock); waiting=false; k_spin_unlock(&reply_lock,key);
    if (p[3]==VT_BEGIN) committed[p[4]]=false;
    if (p[3]==VT_COMMIT && out[11]==VT_OK && dash_debug_u32(out+12)==dash_debug_u32(p+5)) {
        committed[p[4]]=true; saved_crc[p[4]]=dash_debug_u32(out+12);
    }
}

/* Session 0 is Studio over the active USB output. A nonzero session can only
 * come from the encrypted companion worker. Recheck routing for each frame. */
static void call(const uint8_t *p,unsigned len,uint8_t *out,uint32_t session) {
    if (len<VT_HEADER) return;
    memcpy(out,p,VT_HEADER); out[11]=VT_INVALID;
    out[16]=1;
    out[17]=IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)?VT_ESB_CHUNK:VT_CHUNK;
    out[18]=IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)?0:1;
    out[19]=session?3:1;
    if (len>VT_HEADER+out[17] || p[4]>1 || p[3]>VT_PICK) return;
    if (!session && (zmk_endpoint_get_selected().transport!=ZMK_TRANSPORT_USB ||
                     !zmk_usb_is_hid_ready())) { out[11]=VT_TRANSPORT; return; }
    if (k_mutex_lock(&transfer_lock,K_NO_WAIT)) { out[11]=VT_BUSY; return; }
    if (owner!=session && velvet_web_transfer_active()) {
        out[11]=VT_BUSY;
    } else if (p[3]>=VT_DATA && p[3]<=VT_SELECT &&
               (owner!=session || !staged[p[4]])) {
        out[11]=VT_SEQUENCE;
    } else {
        if (owner!=session) {
            owner=session;
            committed[0]=committed[1]=staged[0]=staged[1]=false;
        }
        dispatch(p,len,out);
        if (p[3]==VT_BEGIN && out[11]==VT_OK) staged[p[4]]=true;
    }
    k_mutex_unlock(&transfer_lock);
}
void velvet_web_call(const uint8_t *p,unsigned len,uint8_t *out) {
    call(p,len,out,0);
}
void velvet_web_phone_call(const uint8_t *p,unsigned len,uint8_t *out,uint32_t session) {
    if (session) call(p,len,out,session);
}

#include "usage_bridge.inc"
