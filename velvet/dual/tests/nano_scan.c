/* SPDX-License-Identifier: MIT
 * Host harness for the patched ZMK scan functions and auto_host.c.
 * Run one iteration of the auto thread per tick. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#define CONFIG_VELVET_DUAL_RIGHT 1
#define CONFIG_VELVET_DUAL_SLOT 1
#define CONFIG_ZMK_SPLIT_BLE 1
#define CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS 1
#define CONFIG_ZMK_SPLIT_ESB 0
#define IS_ENABLED(x) (x)
#define LOG_DBG(...)
#define LOG_WRN(...)
#define LOG_ERR(...)
#define LOG_MODULE_REGISTER(...)
#define K_THREAD_DEFINE(...)
#define ZMK_LISTENER(...)
#define ZMK_SUBSCRIPTION(...)
#define ZMK_EV_EVENT_BUBBLE 0
#define ARG_UNUSED(x) (void)(x)
#define K_SEM_DEFINE(name, ...) int name
#define K_MSEC(ms) (ms)
#define k_sleep(ms) return
#define k_sem_reset(s) (*(s) = 0)
#define k_sem_give(s) (*(s) = 1)
static int k_sem_take(int *sem, int ms);
typedef int atomic_t, atomic_val_t;
#define atomic_get(x) (*(x))
#define atomic_inc(x) (++*(x))
#define atomic_or(x, b) (*(x) |= (b))
#define atomic_and(x, b) (*(x) &= (b))
static int atomic_set(int *x, int value) { int old = *x; *x = value; return old; }
static uint32_t now = 5000;
static uint32_t k_uptime_get_32(void) { return now; }
typedef struct zmk_position_state_changed { unsigned position; bool state; } zmk_event_t;
#define as_zmk_position_state_changed(e) (e)
static bool hold, dirty;
static int switches;
bool velvet_mode_held(void) { return hold; }
bool ks_unsaved(void) { return dirty; }
static bool zmk_usb_is_hid_ready(void) { return true; }
void velvet_auto_go_dongle(void) { switches++; }

enum { PERIPHERAL_SLOT_STATE_OPEN, PERIPHERAL_SLOT_STATE_CONNECTING, PERIPHERAL_SLOT_STATE_CONNECTED };
static struct { void *conn; int state; } peripherals[1];
static bool is_enabled = true, is_scanning;
static atomic_t velvet_nano_window;
enum { BT_DATA_MANUFACTURER_DATA, BT_DATA_UUID128_ALL, BT_DATA_UUID128_SOME, BT_DATA_SVC_DATA16 };
struct bt_data { int type; unsigned data_len; uint8_t *data; };
struct net_buf_simple { struct bt_data field; };
struct bt_le_scan_recv_info { uint8_t adv_type; int8_t rssi; };
struct bt_le_scan_cb { void (*recv)(const struct bt_le_scan_recv_info *, struct net_buf_simple *); };
static struct bt_le_scan_cb *listener;
#define bt_le_scan_cb_register(cb) (listener = (cb))
#define bt_data_parse(buf, fn, ctx) fn(&(buf)->field, ctx)
enum { BT_LE_SCAN_TYPE_ACTIVE = 1, BT_GAP_SCAN_FAST_INTERVAL = 96, BT_GAP_SCAN_FAST_WINDOW = 48 };
struct bt_le_scan_param { int type, options, interval, window; };
static int split_callback, starts, stops, busy;
#define split_central_device_found (&split_callback)
static bool running, discovery_running;
static int bt_le_scan_start(const struct bt_le_scan_param *p, void *cb) {
    assert(!running && p->type == BT_LE_SCAN_TYPE_ACTIVE && !p->options);
    if (!cb) assert(p->interval == 48 && p->window == 48);
    if (busy) return -EALREADY;
    starts++;
    running = true;
    discovery_running = cb == split_central_device_found;
    return 0;
}
static int bt_le_scan_stop(void) {
    assert(running && !discovery_running);
    running = false;
    stops++;
    return 0;
}
#include "scan_under_test.h"

enum { OTHER, NANO, DROP, KEY, MARKER } scenario;
static int k_sem_take(int *sem, int ms) {
    assert(running && velvet_host_scanning() && ms == 2000 && !*sem);
    uint8_t data[17] = {255,255,0xab,0xcd,1};
    struct net_buf_simple buf = {{BT_DATA_MANUFACTURER_DATA, sizeof(data), data}};
    struct bt_le_scan_recv_info info = {.adv_type = 4}; /* SCAN_RSP */
    listener->recv(&info, &buf);
    assert(!*sem);
    if (scenario == NANO) {
        data[3] = 0xce;
        listener->recv(&info, &buf);
        assert(*sem);
    } else if (scenario == MARKER) {
        uint8_t marker[] = {VELVET_NANO_MARKER};
        info.adv_type = 0; /* ADV_IND only, without SCAN_RSP */
        buf.field = (struct bt_data){BT_DATA_MANUFACTURER_DATA, sizeof(marker), marker};
        listener->recv(&info, &buf); assert(!*sem);
        buf.field.type = BT_DATA_SVC_DATA16;
        buf.field.data_len--; listener->recv(&info, &buf); assert(!*sem);
        buf.field.data_len++;
        marker[5]++; listener->recv(&info, &buf); assert(!*sem);
        marker[5]--; listener->recv(&info, &buf); assert(*sem);
    } else if (scenario == DROP) {
        peripherals[0].state = PERIPHERAL_SLOT_STATE_OPEN;
        peripherals[0].conn = NULL;
        assert(!start_scanning() && !is_scanning);
    } else if (scenario == KEY) {
        on_key(&(zmk_event_t){33, true});
        assert(*sem);
    }
    return *sem ? 0 : -EAGAIN;
}
static void tick(void) { velvet_auto_run(NULL, NULL, NULL); assert(!velvet_host_scanning()); }
int main(void) {
    peripherals[0].state = PERIPHERAL_SLOT_STATE_CONNECTED;
    peripherals[0].conn = &starts;
    scenario = NANO;
    hold = true; tick(); assert(!starts && !switches);
    hold = false; busy = true; tick(); assert(!starts && !stops && diag_err == -EALREADY);
    busy = false; dirty = true; tick(); assert(!switches && stops == 1 && !diag_err);
    dirty = false; scenario = OTHER; tick(); assert(!switches && stops == 2);
    scenario = KEY; tick(); assert(!switches && stops == 3);
    now += 4000; tick(); assert(starts == 3); /* key still held */
    on_key(&(zmk_event_t){33, false});
    now += 2999; tick(); assert(starts == 3);
    now++; scenario = NANO; tick(); assert(switches == 1 && stops == 4 && !running);
    scenario = DROP; tick(); assert(is_scanning && discovery_running && running && starts == 6);
    scenario = NANO; tick(); assert(switches == 2 && starts == 6 && stops == 5 && running);
    assert(diag_scans == 6 && diag_heard == 3);
    scenario = MARKER; tick(); assert(switches == 3 && running && stops == 5);
    is_scanning = running = discovery_running = false;
    peripherals[0].state = PERIPHERAL_SLOT_STATE_CONNECTED;
    peripherals[0].conn = &starts;
    dirty = true; tick(); assert(switches == 3 && !running);
    dirty = false; tick(); assert(switches == 4 && !running && stops == 7);
    return 0;
}
