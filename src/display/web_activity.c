/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include "web_transfer.h"
static struct k_spinlock activity_lock;
static struct vt_activity activity;
static uint32_t touched;
static bool leased;
bool velvet_web_idle(unsigned ms) {
    k_spinlock_key_t key=k_spin_lock(&activity_lock);
    bool idle=vt_idle(&activity,k_uptime_get_32(),ms);
    k_spin_unlock(&activity_lock,key);
    return idle;
}
void velvet_web_touch(void) {
    k_spinlock_key_t key=k_spin_lock(&activity_lock);
    touched=k_uptime_get_32(); leased=true;
    k_spin_unlock(&activity_lock,key);
}
bool velvet_web_transfer_active(void) {
    k_spinlock_key_t key=k_spin_lock(&activity_lock);
    bool live=leased && (uint32_t)(k_uptime_get_32()-touched)<VT_LEASE_MS;
    k_spin_unlock(&activity_lock,key);
    return live;
}
void velvet_web_finish(void) {
    k_spinlock_key_t key=k_spin_lock(&activity_lock); leased=false;
    k_spin_unlock(&activity_lock,key);
}
static int activity_event(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *e=as_zmk_position_state_changed(eh);
    if (e) {
        k_spinlock_key_t key=k_spin_lock(&activity_lock);
#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT) || IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT)
        if(e->source==ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL){
            extern void velvet_count_key(unsigned,bool);
            velvet_count_key(e->position,e->state);
        }
#endif
        vt_key(&activity,e->position,e->state,k_uptime_get_32());
        k_spin_unlock(&activity_lock,key);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(velvet_web_activity,activity_event);
ZMK_SUBSCRIPTION(velvet_web_activity,zmk_position_state_changed);
