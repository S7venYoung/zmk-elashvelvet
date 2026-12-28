/* SPDX-License-Identifier: MIT */
/* Exercise the Nano path with the same slot gate used by the two BLE images. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#define IS_ENABLED(x) (x)
#define CONFIG_SHIELD_VELVET_NANO_DONGLE 1
#define CONFIG_ZMK_SPLIT_ROLE_CENTRAL 1
#define APP_TS_STOPPED 0
#define RADIO_IRQn 1
typedef int atomic_t, zmk_split_esb_timeslot_callback_type_t;
#define atomic_get(p) (*(p))
#define atomic_inc(p) ((*(p))++)
static int atomic_set(int *p, int v) { int old = *p; *p = v; return old; }
static bool enabled;
static int armed, stops, shutdowns, setup_error, init_error;
#define NVIC_GetEnableIRQ(x) enabled
#define NVIC_EnableIRQ(x) do { enabled = true; armed++; } while (0)
#define NVIC_ClearPendingIRQ(x) ((void)0)
static struct { int EVENTS_READY, EVENTS_END; } radio;
#define NRF_RADIO (&radio)
struct esb_config { int value; };
static int esb_init(struct esb_config *cfg) { (void)cfg; return init_error; }
static int esb_link_radio_setup(void) { assert(enabled); return setup_error; }
static void esb_stop_rx(void) { stops++; }
static void esb_disable(void) { shutdowns++; }
#include "../slot.inc"
int main(void) {
    uint32_t stats[4];
    init_error = 1;
    ownership(1);
    assert(!velvet_slot_active() && !enabled);
    init_error = 0;
    ownership(1);
    assert(velvet_slot_active() && enabled && armed == 1);
    velvet_radio_irq_seen();
    radio.EVENTS_READY = radio.EVENTS_END = 1;
    ownership(APP_TS_STOPPED);
    ownership(APP_TS_STOPPED);
    assert(!velvet_slot_active() && enabled && stops == 1 && shutdowns == 1);
    velvet_nano_radio_stats(stats);
    for (int i = 0; i < 4; i++) assert(stats[i] == 1);
    setup_error = 1;
    ownership(1);
    assert(!velvet_slot_active() && enabled && armed == 1 && shutdowns == 2);
    return 0;
}
