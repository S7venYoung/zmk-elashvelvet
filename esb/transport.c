// SPDX-License-Identifier: MIT
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include "app_esb.h"
#include "wire.h"
#include <zmk/split/transport/central.h>
#include <zmk/split/transport/peripheral.h>

BUILD_ASSERT(sizeof(struct frame) <= CONFIG_ESB_MAX_PAYLOAD_LENGTH);
BUILD_ASSERT(CONFIG_ESB_PIPE_COUNT >= PEERS);
#define ID CONFIG_ZMK_SPLIT_ESB_PERIPHERAL_ID
static atomic_t enabled, initialized;
static atomic_t online;
static int radio_start(void) {
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB_USE_TIMESLOT)
    return zmk_split_esb_set_enable(true);
#else
    return 0;
#endif
}
#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static atomic_t sequence;
#else
#include <esb.h>
#endif
static void drain(struct k_work *work);
static K_WORK_DEFINE(rx_work, drain);
static void tick(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(timer, tick);
K_MSGQ_DEFINE(incoming, sizeof(struct frame), 16, 4);

static void receive(app_esb_event_t *event) {
    if (event->evt_type != APP_ESB_EVT_RX || event->data_length != sizeof(struct frame)) return;
    struct frame f;
    memcpy(&f, event->buf, sizeof(f));
    if (f.version != LINK_VERSION || f.source >= PEERS || f.source != event->pipe) return;
    if (!k_msgq_put(&incoming, &f, K_NO_WAIT)) k_work_submit(&rx_work);
}

#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static int send_frame(struct frame *f) {
    if (!atomic_get(&initialized) || !atomic_get(&enabled)) return -ENODEV;
    f->version = LINK_VERSION;
    app_esb_data_t tx = {.pipe = f->source, .data = (uint8_t *)f, .len = sizeof(*f),
                         .msg_id = (uint16_t)(atomic_inc(&sequence) + 1), .max_retry = 0};
    return zmk_split_esb_send(&tx);
}

#endif
static int enable(bool on) {
    if (atomic_set(&enabled, on) == on) return 0;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ESB_USE_TIMESLOT)
    int err = !atomic_get(&initialized) ? 0 : (on ? radio_start() : zmk_split_esb_set_enable(false));
    if (err) { atomic_set(&enabled, !on); return err; }
#endif
    if (on) k_work_reschedule(&timer, K_MSEC(50));
    else k_work_cancel_delayable(&timer);
    return 0;
}

static struct zmk_split_transport_status status(void) {
    int mask = atomic_get(&online);
    int full = IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) ? 7 : 1;
    return (struct zmk_split_transport_status){.available = true, .enabled = atomic_get(&enabled),
        .connections = mask == full ? ZMK_SPLIT_TRANSPORT_CONNECTIONS_STATUS_ALL_CONNECTED :
                       mask ? ZMK_SPLIT_TRANSPORT_CONNECTIONS_STATUS_SOME_CONNECTED :
                              ZMK_SPLIT_TRANSPORT_CONNECTIONS_STATUS_DISCONNECTED};
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static struct peer peers[PEERS];
static atomic_t received[PEERS];
void velvet_esb_diagnostics(uint8_t *out) {
    out[0] = atomic_get(&online);
    out[3] = LINK_VERSION;
    for (int i = 0; i < PEERS; i++) {
        uint32_t count = atomic_get(&received[i]);
        memcpy(out + 4 + i * 4, &count, 4);
    }
}
static int sources(uint8_t *out) {
    for (int i = 0; i < PEERS; i++) out[i] = i;
    return PEERS;
}
/* ACK payloads are consumed by RX or discarded when MPSL yields.
 * Refill both pipes at every PRX timeslot, never FIFO old display samples. */
static struct frame screens[2][2];
static atomic_t published[2];
void velvet_refill_ack(void) {
    for (int i = 0; i < 2; i++) {
        struct frame *f = &screens[i][atomic_get(&published[i])];
        if (!f->version) continue;
        struct esb_payload tx = {.pipe = i, .length = sizeof(*f)};
        memcpy(tx.data, f, sizeof(*f));
        (void)esb_write_payload(&tx);
    }
}
K_MUTEX_DEFINE(screen_lock);
static int command(uint8_t source, struct zmk_split_transport_central_command cmd) {
    if (source >= PEERS) return -EINVAL;
    if (cmd.type != ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_RELAY_EVENT) return -ENOTSUP;
    if (source == PAD_ID) return 0;
    const struct zmk_split_relay_event_payload *r = &cmd.data.relay_event;
    bool dash = !strcmp(r->event_type, "vldash") && r->header.event_data_size == 22;
    bool layer = !strcmp(r->event_type, "vlcat") && r->header.event_data_size == 2;
    if (!dash && !layer) return -ENOTSUP;
    k_mutex_lock(&screen_lock, K_FOREVER);
    int old = atomic_get(&published[source]);
    struct frame *f = &screens[source][old ^ 1];
    *f = screens[source][old];
    f->source = source;
    if (dash) {
        f->version = LINK_VERSION;
        f->kind = DASHBOARD;
    }
    memcpy(f->data + (dash ? 0 : 22), r->event_data, r->header.event_data_size);
    atomic_set(&published[source], old ^ 1);
    k_mutex_unlock(&screen_lock);
    return 0;
}
static int callback(zmk_split_transport_central_status_changed_cb_t cb) { return 0; }
static const struct zmk_split_transport_central_api api = {
    .get_available_source_ids = sources, .send_command = command, .set_enabled = enable,
    .get_status = status, .set_status_callback = callback};
ZMK_SPLIT_TRANSPORT_CENTRAL_REGISTER(velvet_radio, &api, 2);

static void apply(uint8_t id, const uint8_t *keys) {
    struct peer *p = &peers[id];
    for (unsigned i = 0; i < 77; i++) {
        unsigned b = i / 8, mask = BIT(i % 8);
        if (!((p->keys[b] ^ keys[b]) & mask)) continue;
        struct zmk_split_transport_peripheral_event ev = {
            .type = ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_KEY_POSITION_EVENT,
            .data.key_position_event = {.position = i, .pressed = !!(keys[b] & mask)}};
        if (zmk_split_transport_central_peripheral_event_handler(&velvet_radio, id, ev) >= 0)
            p->keys[b] ^= mask;
    }
}
static void tick(struct k_work *work) {
    for (int i = 0; i < PEERS; i++) {
        if (!expired(&peers[i], k_uptime_get_32())) continue;
        apply(i, (uint8_t[KEY_BYTES]){0});
        peers[i].live = false;
        atomic_clear_bit(&online, i);
    }
    k_work_reschedule(&timer, K_MSEC(100));
}
static void drain(struct k_work *work) {
    struct frame f;
    while (!k_msgq_get(&incoming, &f, K_NO_WAIT)) {
        uint8_t id = f.source;
        if (f.kind == STATE) {
            if (accept_state(&peers[id], &f, k_uptime_get_32())) {
                atomic_set_bit(&online, id);
                atomic_inc(&received[id]);
                apply(id, f.data);
                static uint8_t battery[PEERS];
                uint8_t encoded = f.data[KEY_BYTES];
                if (encoded && encoded <= 101 && battery[id] != encoded) {
                    battery[id] = encoded;
                    struct zmk_split_transport_peripheral_event ev = {
                        .type = ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_BATTERY_EVENT,
                        .data.battery_event.level = encoded - 1};
                    zmk_split_transport_central_peripheral_event_handler(&velvet_radio, id, ev);
                }
            }
            continue;
        }
        if (id == PAD_ID || f.data[1] != id || (f.kind != HALF && f.kind != DISPLAY_ACK)) continue;
        struct zmk_split_transport_peripheral_event ev = {
            .type = ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_RELAY_EVENT};
        uint8_t len = f.kind == HALF ? 5 : 12;
        strcpy(ev.data.relay_event.event_type, f.kind == HALF ? "vlthalf" : "vldack");
        ev.data.relay_event.header.event_data_size = len;
        memcpy(ev.data.relay_event.event_data, f.data, len);
        zmk_split_transport_central_peripheral_event_handler(&velvet_radio, id, ev);
    }
}
#else
BUILD_ASSERT(ID < PEERS);
static struct k_spinlock lock;
static struct frame state = {.source = ID, .kind = STATE};
static atomic_t last_display, seen;
#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT)
extern uint8_t velvet_left_identity(void);
#define HOST_LINK (velvet_left_identity() != 0)
#else
#define HOST_LINK false
#endif
bool velvet_esb_connected(void) {
    return atomic_get(&seen) && (uint32_t)(k_uptime_get_32() - atomic_get(&last_display)) < 4000;
}
static int snapshot(int pos, bool pressed) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (pos >= 0) WRITE_BIT(state.data[pos / 8], pos % 8, pressed);
    else if (HOST_LINK) memset(state.data, 0, KEY_BYTES);
    state.serial++;
    struct frame f = state;
    k_spin_unlock(&lock, key);
    return HOST_LINK ? 0 : send_frame(&f);
}
static void tick(struct k_work *work) {
    snapshot(-1, false);
    atomic_set(&online, !HOST_LINK && velvet_esb_connected());
    k_work_reschedule(&timer, K_MSEC(100 + ID * 7));
}
int velvet_esb_report(const struct zmk_split_transport_peripheral_event *ev) {
    if (ev->type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_BATTERY_EVENT) {
        k_spinlock_key_t key = k_spin_lock(&lock);
        state.data[KEY_BYTES] = ev->data.battery_event.level + 1;
        k_spin_unlock(&lock, key);
        return 0;
    }
    if (ev->type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_KEY_POSITION_EVENT) {
        unsigned pos = ev->data.key_position_event.position;
        if (!owns_key(ID, pos)) return -ERANGE;
        return snapshot(pos, ev->data.key_position_event.pressed);
    }
#if IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT)
    if (ev->type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_RELAY_EVENT) {
        const __typeof__(ev->data.relay_event) *r = &ev->data.relay_event;
        struct frame f = {.source = ID};
        if (!strcmp(r->event_type, "vlthalf") && r->header.event_data_size == 5) f.kind = HALF;
        else if (!strcmp(r->event_type, "vldack") && r->header.event_data_size == 12) f.kind = DISPLAY_ACK;
        else return -ENOTSUP;
        memcpy(f.data, r->event_data, r->header.event_data_size);
        return send_frame(&f);
    }
#endif
    return -ENOTSUP;
}
static int callback(zmk_split_transport_peripheral_status_changed_cb_t cb) { return 0; }
static const struct zmk_split_transport_peripheral_api api = {
    .report_event = velvet_esb_report, .set_enabled = enable, .get_status = status,
    .set_status_callback = callback};
#if !IS_ENABLED(CONFIG_VELVET_DUAL_LEFT)
ZMK_SPLIT_TRANSPORT_PERIPHERAL_REGISTER(velvet_radio, &api, 2);
#else
/* Left keeps BLE registered for the standalone right. Select ESB before BLE dispatch. */
static const struct zmk_split_transport_peripheral velvet_radio = {.api = &api};
#endif
static void drain(struct k_work *work) {
    struct frame f;
    while (!k_msgq_get(&incoming, &f, K_NO_WAIT)) {
#if IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT)
        if (HOST_LINK || f.source != ID || ID == PAD_ID ||
            (f.kind != DASHBOARD && f.kind != LAYER)) continue;
        struct zmk_split_transport_central_command cmd = {
            .type = ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_RELAY_EVENT};
        struct zmk_split_relay_event_payload *r = &cmd.data.relay_event;
        strcpy(r->event_type, f.kind == DASHBOARD ? "vldash" : "vlcat");
        r->header.event_data_size = f.kind == DASHBOARD ? 22 : 2;
        memcpy(r->event_data, f.data, r->header.event_data_size);
        atomic_set(&last_display, k_uptime_get_32());
        atomic_set(&seen, 1);
        zmk_split_transport_peripheral_command_handler(&velvet_radio, cmd);
        if (f.kind == DASHBOARD && f.data[22] == 1) {
            strcpy(r->event_type, "vlcat");
            r->header.event_data_size = 2;
            memcpy(r->event_data, &f.data[22], 2);
            zmk_split_transport_peripheral_command_handler(&velvet_radio, cmd);
        }
#endif
    }
}
#endif

static int start_radio(void) {
    int err = zmk_split_esb_init(IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) ?
                                 APP_ESB_MODE_PRX : APP_ESB_MODE_PTX, receive);
#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT)
    if (!err) err = enable(true);
#endif
    if (err) return err;
    atomic_set(&initialized, 1);
    return atomic_get(&enabled) ? radio_start() : 0;
}
SYS_INIT(start_radio, APPLICATION, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);
