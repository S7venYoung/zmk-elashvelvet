/* SPDX-License-Identifier: MIT */
#include <errno.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "../link.h"

LOG_MODULE_REGISTER(velvet_link, CONFIG_ZMK_LOG_LEVEL);

#if IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT)
#include <zmk/ble.h>
/* A separate nonconnectable legacy packet lets the left find this host
 * even while the ordinary HID advertising set is connected to a computer. */
static struct bt_le_ext_adv *beacon;
static bool beacon_running;
extern int velvet_host_transport_start(void);
static const struct bt_data beacon_data[] = {
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, VELVET_HOST_BEACON_UUID),
};
static void beacon_tick(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(beacon_work, beacon_tick);
static void beacon_tick(struct k_work *work) {
    ARG_UNUSED(work);
    int scan_err = velvet_host_transport_start();
    int err = 0;
    if (!beacon) {
        const struct bt_le_adv_param param = {
            .id = BT_ID_DEFAULT, .options = BT_LE_ADV_OPT_USE_IDENTITY,
            .interval_min = 160, .interval_max = 240,
        };
        err = bt_le_ext_adv_create(&param, NULL, &beacon);
    }
    if (!err && !beacon_running) {
        err = bt_le_ext_adv_set_data(beacon, beacon_data, ARRAY_SIZE(beacon_data), NULL, 0);
        if (!err) err = bt_le_ext_adv_start(beacon, BT_LE_EXT_ADV_START_DEFAULT);
        if (!err || err == -EALREADY) beacon_running = true;
    }
    if (err && err != -EALREADY) LOG_WRN("Host beacon retry (%d)", err);
    if (!beacon_running || scan_err) k_work_reschedule(&beacon_work, K_SECONDS(1));
}
__attribute__((used, noinline))
void velvet_link_start(void) {
    /* settings_load() restores the old GAP name even after a UF2 update. */
    if (velvet_legacy_host_name(bt_get_name())) {
        char name[] = CONFIG_BT_DEVICE_NAME;
        int err = zmk_ble_set_device_name(name);
        if (err) LOG_WRN("Host BLE name update failed (%d)", err);
    }
    k_work_schedule(&beacon_work, K_NO_WAIT);
}
#else
#include <zephyr/sys/atomic.h>
#include <zmk/split/bluetooth/peripheral.h>

static uint8_t host_identity;
static atomic_t seen, last_seen;
static struct k_spinlock peer_lock;
static bt_addr_le_t known_host;
static bool scan_started, callback_registered, identity_ready;

static void remember_host(const struct bt_bond_info *info, void *user_data) {
    bt_addr_le_copy(user_data, &info->addr);
}
static bool match_beacon(struct bt_data *data, void *user_data) {
    const uint8_t uuid[] = {VELVET_HOST_BEACON_UUID};
    if ((data->type == BT_DATA_UUID128_ALL || data->type == BT_DATA_UUID128_SOME) &&
        data->data_len % sizeof(uuid) == 0) {
        for (unsigned i = 0; i < data->data_len; i += sizeof(uuid)) {
            if (!memcmp(data->data + i, uuid, sizeof(uuid))) {
                *(bool *)user_data = true;
                return false;
            }
        }
    }
    return true;
}
static void scan_recv(const struct bt_le_scan_recv_info *info, struct net_buf_simple *data) {
    bool match = false;
    /* bt_data_parse consumes the buffer. Never mutate another listener's view. */
    struct net_buf_simple copy = *data;
    bt_data_parse(&copy, match_beacon, &match);
    if (!match) return;
    k_spinlock_key_t key = k_spin_lock(&peer_lock);
    bool allowed = bt_addr_le_eq(&known_host, BT_ADDR_LE_NONE) ||
                   bt_addr_le_eq(info->addr, &known_host);
    k_spin_unlock(&peer_lock, key);
    if (!allowed) return;
    atomic_set(&last_seen, k_uptime_get_32());
    atomic_set(&seen, 1);
}
static struct bt_le_scan_cb scan_callbacks = {.recv = scan_recv};
static void select_host(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(select_work, select_host);
static void select_host(struct k_work *work) {
    ARG_UNUSED(work);
    int err = 0;
    if (!identity_ready) {
        size_t count = 0;
        bt_id_get(NULL, &count);
        int id = count >= 2 ? 1 : bt_id_create(NULL, NULL);
        if (id != 1) {
            LOG_WRN("Left host identity retry (%d)", id);
            goto retry;
        }
        host_identity = 1;
        identity_ready = true;
    }
    bt_addr_le_t peer = bt_addr_le_none;
    bt_foreach_bond(host_identity, remember_host, &peer);
    k_spinlock_key_t key = k_spin_lock(&peer_lock);
    bt_addr_le_copy(&known_host, &peer);
    k_spin_unlock(&peer_lock, key);
    if (!callback_registered) {
        bt_le_scan_cb_register(&scan_callbacks);
        callback_registered = true;
    }
    if (!scan_started) {
        const struct bt_le_scan_param param = {
            .type = BT_LE_SCAN_TYPE_PASSIVE,
            .interval = 320, .window = 80,
        };
        err = bt_le_scan_start(&param, NULL);
        /* An existing scan still delivers registered callbacks. */
        if (err && err != -EALREADY) {
            LOG_WRN("Left host scan retry (%d)", err);
            goto retry;
        }
        scan_started = true;
    }
    unsigned current = velvet_left_identity() == host_identity ? 1 : 0;
    bool live = velvet_host_live(atomic_get(&seen) != 0,
                                (uint32_t)atomic_get(&last_seen), k_uptime_get_32());
    unsigned next = velvet_choose_host(current, live, zmk_split_bt_peripheral_is_connected());
    if (next != current) {
        err = velvet_left_select_identity(next ? host_identity : BT_ID_DEFAULT);
        if (err) LOG_WRN("Left host selection retry (%d)", err);
    }
retry:
    k_work_reschedule(&select_work, K_MSEC(500));
}
__attribute__((used, noinline))
void velvet_link_start(void) {
    bt_addr_le_copy(&known_host, BT_ADDR_LE_NONE);
    k_work_schedule(&select_work, K_NO_WAIT);
}
#endif
