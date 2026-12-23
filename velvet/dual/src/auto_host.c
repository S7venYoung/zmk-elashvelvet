/* SPDX-License-Identifier: MIT
 * Standalone image: listen for the Nano now and then, and return to Dongle
 * mode when it is plugged into a running computer. */
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/usb.h>
#include "../auto.h"

LOG_MODULE_REGISTER(velvet_auto, CONFIG_ZMK_LOG_LEVEL);

#define START_MS 15000
#define QUIET_MS 5000u
#define LISTEN_MS 2000
#define REST_MS 10000

extern void velvet_wake_radio(void);
extern bool ks_unsaved(void);
static atomic_t scanning, heard, last_key;
static K_SEM_DEFINE(finish, 0, 1);

/* Read by the ESB grant callback: yield short gaps only during a scan. */
bool velvet_host_scanning(void);
bool velvet_host_scanning(void) { return atomic_get(&scanning) != 0; }

static void end_listening(void) {
    if (!atomic_set(&scanning, 0)) return;
    velvet_wake_radio();
    k_sem_give(&finish);
}
/* Keys from either half. The first one gives the radio back at once. */
static int on_key(const zmk_event_t *eh) {
    atomic_set(&last_key, (atomic_val_t)k_uptime_get_32());
    end_listening();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(velvet_auto, on_key);
ZMK_SUBSCRIPTION(velvet_auto, zmk_position_state_changed);

static bool find_frame(struct bt_data *data, void *found) {
    if (data->type == BT_DATA_MANUFACTURER_DATA && velvet_is_nano_frame(data->data, data->data_len))
        *(bool *)found = true;
    return !*(bool *)found;
}
static void on_report(const struct bt_le_scan_recv_info *info, struct net_buf_simple *data) {
    ARG_UNUSED(info);
    /* Parsing consumes the buffer. Leave the original for other listeners. */
    struct net_buf_simple copy = *data;
    bool found = false;
    bt_data_parse(&copy, find_frame, &found);
    if (!found) return;
    atomic_set(&heard, 1);
    end_listening();
}
static struct bt_le_scan_cb callbacks = {.recv = on_report};

static bool typed_recently(void) {
    return k_uptime_get_32() - (uint32_t)atomic_get(&last_key) < QUIET_MS;
}
/* 1: heard the Nano, 0: listened to the end without it, negative: no result. */
static int listen(void) {
    static bool running;
    int err;
    if (running) {
        err = bt_le_scan_stop();
        if (err && err != -EALREADY) return err;
        running = false;
    }
    const struct bt_le_scan_param param = {
        .type = BT_LE_SCAN_TYPE_PASSIVE, .interval = 48, .window = 48,
    };
    atomic_set(&heard, 0);
    k_sem_reset(&finish);
    err = bt_le_scan_start(&param, NULL);
    if (err) return err;
    running = true;
    atomic_set(&scanning, 1);
    /* A key pressed while the scan was starting did not see "scanning". */
    bool cut = typed_recently() || k_sem_take(&finish, K_MSEC(LISTEN_MS)) == 0;
    atomic_set(&scanning, 0);
    velvet_wake_radio();
    err = bt_le_scan_stop();
    if (!err || err == -EALREADY) running = false;
    if (atomic_get(&heard)) return 1;
    return cut ? -EINTR : 0;
}

__attribute__((used, noinline))
void velvet_auto_run(void *a, void *b, void *c) {
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    uint8_t misses = 0;
    bt_le_scan_cb_register(&callbacks);
    for (;;) {
        /* A cable means the user wants this mode, and may be using Studio. */
        if (typed_recently() || zmk_usb_is_hid_ready()) {
            k_sleep(K_SECONDS(1));
            continue;
        }
        int result = listen();
        if (result < 0) {
            if (result != -EINTR) LOG_WRN("Nano search failed (%d)", result);
            k_sleep(K_SECONDS(1));
            continue;
        }
        switch (velvet_presence(&misses, velvet_mode_held(), result)) {
        case VELVET_GO_DONGLE:
            /* Never drop edits that Studio has not saved yet. */
            if (!ks_unsaved() && !typed_recently()) velvet_auto_go_dongle();
            break;
        case VELVET_RELEASE_HOLD:
            velvet_auto_release_hold();
            break;
        default:
            break;
        }
        k_sleep(K_MSEC(REST_MS));
    }
}
/* HCI calls may wait for the controller. Keep them off the system workqueue. */
K_THREAD_DEFINE(velvet_auto_tid, 4096, velvet_auto_run, NULL, NULL, NULL,
                K_LOWEST_APPLICATION_THREAD_PRIO, 0, START_MS);
