// SPDX-License-Identifier: MIT
/* Included in damex esb_link.c. The hop engine and packet dispatch belong to
 * damex. Only the two boards sharing RADIO with BLE need this ownership gate. */
#include "timeslot.h"
static struct esb_config saved_radio;
static atomic_t in_slot;
#if IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT) && IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static atomic_t grants, starts, last_failure;
void velvet_host_radio_stats(uint32_t *values);
void velvet_host_radio_stats(uint32_t *values) {
    values[0] = atomic_get(&grants);
    values[1] = atomic_get(&starts);
    values[2] = atomic_get(&last_failure);
    values[3] = atomic_get(&velvet_rx_count);
}
#endif

bool velvet_slot_active(void);
bool velvet_slot_active(void) {
    return atomic_get(&in_slot) != 0;
}

#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
/* Preserve left key bursts across short BLE windows. Producer is serialized
 * by submit_payload's IRQ lock. The MPSL callback drains published slots. */
#define HOLD_COUNT 8
static struct esb_payload held[HOLD_COUNT];
static atomic_t head, tail;
int velvet_slot_send(const struct esb_payload *payload);
int velvet_slot_send(const struct esb_payload *payload) {
    unsigned int put = (unsigned int)atomic_get(&head);
    unsigned int next = (put + 1U) % HOLD_COUNT;
    if (velvet_slot_active() && put == (unsigned int)atomic_get(&tail))
        return esb_write_payload(payload);
    if (next == (unsigned int)atomic_get(&tail)) return -ENOMEM;
    held[put] = *payload;
    atomic_set(&head, (atomic_val_t)next);
    return 0;
}
#endif

static void ownership(zmk_split_esb_timeslot_callback_type_t signal) {
    if (signal == APP_TS_STOPPED) {
        if (!atomic_set(&in_slot, 0)) return;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
        (void)esb_stop_rx();
#endif
        esb_disable();
        NVIC_ClearPendingIRQ(RADIO_IRQn);
        return;
    }
#if IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT) && IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    atomic_inc(&grants);
    int err = esb_init(&saved_radio);
    if (err) {
        atomic_set(&last_failure, err);
        return;
    }
    err = esb_link_radio_setup();
    if (err) {
        atomic_set(&last_failure, err - 1000);
        esb_disable();
        return;
    }
    atomic_inc(&starts);
#else
    if (esb_init(&saved_radio)) return;
    if (esb_link_radio_setup()) {
        esb_disable();
        return;
    }
#endif
    atomic_set(&in_slot, 1);
#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    while (atomic_get(&head) != atomic_get(&tail)) {
        unsigned int take = (unsigned int)atomic_get(&tail);
        if (esb_write_payload(&held[take])) break;
        atomic_set(&tail, (atomic_val_t)((take + 1U) % HOLD_COUNT));
    }
#endif
}
