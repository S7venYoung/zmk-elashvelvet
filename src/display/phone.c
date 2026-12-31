/* SPDX-License-Identifier: MIT */
/* Physically enrolled LE management peripheral with one dedicated bond. Never changes output or
 * looks up a keyboard profile. The application worker is the only caller
 * allowed to wait for panel replies. */
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include "web_transfer.h"
#include "common/phone_uuid.h"
#include "common/phone_frame.h"
#include "common/usage.h"
#include <zephyr/sys/byteorder.h>

BUILD_ASSERT(CONFIG_BT_ID_MAX == 2);
BUILD_ASSERT(IS_ENABLED(CONFIG_BT_BONDABLE_PER_CONNECTION));
BUILD_ASSERT(IS_ENABLED(CONFIG_BT_SETTINGS));
BUILD_ASSERT(!IS_ENABLED(CONFIG_BT_KEYS_OVERWRITE_OLDEST));
static bool enrolled;
static int64_t forget_until;
static void mark_enrolled(const struct bt_bond_info *bond, void *data) {
    ARG_UNUSED(bond);
    *(bool *)data = true;
}
#define WINDOW_MS 60000U
static struct bt_le_ext_adv *advertiser;
static struct k_spinlock lock;
static struct bt_conn *peer;
static bool offered, busy, closing, stats_granted;
static atomic_t grant_request;
static uint8_t stats_reply[256];
static unsigned stats_len;
static uint32_t epoch, last;
static struct vlink_rx rx;
static uint8_t reply[VLINK_SIZE];
struct request {
    uint32_t epoch;
    uint8_t len, data[VT_HEADER + VT_CHUNK];
};
K_MSGQ_DEFINE(velvet_link_requests, sizeof(struct request), 1, 4);

static void reconnect(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(resume_work, reconnect);
static bool live(void) {
    return !closing && ((offered && enrolled) || (uint32_t)(k_uptime_get_32() - last) < WINDOW_MS);
}
bool velvet_phone_pairing(struct bt_conn *conn) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    /* Pairing creates new keys. A bonded phone resumes encryption using
     * its existing LTK without passing through this callback. */
    bool allowed = conn == peer && live() && !enrolled;
    k_spin_unlock(&lock, key);
    return allowed;
}
static void expire(struct k_work *work) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (offered && enrolled) {
        k_spin_unlock(&lock,key);
        return;
    }
    uint32_t age = k_uptime_get_32() - last;
    if (age < WINDOW_MS) {
        k_spin_unlock(&lock, key);
        k_work_reschedule(k_work_delayable_from_work(work), K_MSEC(WINDOW_MS - age));
        return;
    }
    bool stop = offered;
    offered = false;
    closing = true;
    struct bt_conn *c = peer ? bt_conn_ref(peer) : NULL;
    k_spin_unlock(&lock, key);
    if (stop && advertiser) bt_le_ext_adv_stop(advertiser);
    if (c) {
        bt_conn_disconnect(c, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        bt_conn_unref(c);
    }
}
static K_WORK_DELAYABLE_DEFINE(timeout_work, expire);

static void offer_link(int request) {
    /* -1 is the passive path after boot or disconnect. It must never
     * create a fresh pairing window, including after an explicit reset. */
    bool automatic = request < 0;
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (peer || (offered && request < 1) || busy) {
        bool retry = automatic && busy && !peer && !offered;
        k_spin_unlock(&lock, key);
        if (retry) k_work_reschedule(&resume_work,K_SECONDS(2));
        return;
    }
    bool was_offered = offered;
    k_spin_unlock(&lock, key);
    if (request == 2) {
        /* Two separate long holds. Never unpair the default HID identity. */
        int64_t now = k_uptime_get();
        if (now >= forget_until) {
            forget_until = now + 30000;
            return;
        }
        forget_until = 0;
        if (advertiser && bt_le_ext_adv_stop(advertiser)) return;
        key=k_spin_lock(&lock);
        if (peer) {
            k_spin_unlock(&lock,key);
            return;
        }
        offered=false;
        closing=true;
        stats_granted=false;
        k_spin_unlock(&lock,key);
        k_work_cancel_delayable(&resume_work);
        k_work_cancel_delayable(&timeout_work);
        (void)bt_unpair(VELVET_LINK_ID, NULL);
        return;
    }
    if (request == 1) {
        if (was_offered && advertiser) (void)bt_le_ext_adv_stop(advertiser);
        key = k_spin_lock(&lock);
        if (peer) {
            k_spin_unlock(&lock, key);
            return;
        }
        offered = false;
        k_spin_unlock(&lock, key);
        k_work_cancel_delayable(&resume_work);
        k_work_cancel_delayable(&timeout_work);
        (void)bt_unpair(VELVET_LINK_ID, NULL);
    }
    if (!automatic) forget_until = 0;
    size_t count = 0;
    bt_id_get(NULL, &count);
    if (count < 2) {
        if (automatic || bt_id_create(NULL, NULL) != VELVET_LINK_ID) return;
    }
    bool has_phone = false;
    bt_foreach_bond(VELVET_LINK_ID, mark_enrolled, &has_phone);
    if (automatic && !has_phone) return;
    const struct bt_le_adv_param param = {
        .id = VELVET_LINK_ID,
        .options = BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY,
        .interval_min = has_phone ? 1200 : 160,
        .interval_max = has_phone ? 1280 : 192,
    };
    if (!advertiser) {
        if (bt_le_ext_adv_create(&param, NULL, &advertiser)) goto retry;
    } else if (bt_le_ext_adv_update_param(advertiser, &param)) goto retry;
    const struct bt_data ad[] = {
        BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
        BT_DATA_BYTES(BT_DATA_UUID128_ALL, VELVET_LINK_UUID(0)),
    };
    static const struct bt_data scan[] = {
        BT_DATA(BT_DATA_NAME_COMPLETE, VELVET_LINK_NAME, sizeof(VELVET_LINK_NAME)-1),
    };
    if (bt_le_ext_adv_set_data(advertiser, ad, ARRAY_SIZE(ad), scan, ARRAY_SIZE(scan))) goto retry;
    key = k_spin_lock(&lock);
    closing = false;
    offered = true;
    enrolled = has_phone;
    stats_granted = has_phone || request == 1;
    last = k_uptime_get_32();
    k_spin_unlock(&lock, key);
    if (bt_le_ext_adv_start(advertiser, BT_LE_EXT_ADV_START_DEFAULT)) {
        key = k_spin_lock(&lock);
        offered = false;
        k_spin_unlock(&lock, key);
        goto retry;
    }
    if (!has_phone) k_work_reschedule(&timeout_work, K_MSEC(WINDOW_MS));
    return;
retry:
    if (has_phone) k_work_reschedule(&resume_work,K_SECONDS(5));
}
static void reconnect(struct k_work *work) {
    ARG_UNUSED(work);
    offer_link(-1);
}
static int resume_after_boot(void) {
    k_work_schedule(&resume_work,K_SECONDS(5));
    return 0;
}
SYS_INIT(resume_after_boot, APPLICATION, 99);
static void open_link(struct k_work *work) {
    ARG_UNUSED(work);
    offer_link(atomic_set(&grant_request,0));
}
static K_WORK_DEFINE(open_work, open_link);
void velvet_phone_open(uint32_t held_ms) {
    atomic_set(&grant_request, held_ms >= 10000 ? 2 : held_ms >= 4000 ? 1 : 0);
    k_work_submit(&open_work);
}
bool velvet_usage_live(uint32_t session){
    k_spinlock_key_t key=k_spin_lock(&lock);
    bool ok=peer && epoch==session && stats_granted && live();
    k_spin_unlock(&lock,key);
    return ok;
}

static void connected(struct bt_conn *conn, uint8_t err) {
    struct bt_conn_info info;
    if (err || bt_conn_get_info(conn, &info) || info.id != VELVET_LINK_ID ||
        info.role != BT_CONN_ROLE_PERIPHERAL) return;
    /* A short theme-only window must never enroll a statistics reader. */
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool remember = stats_granted;
    k_spin_unlock(&lock,key);
    int rc = bt_conn_set_bondable(conn, remember);
    key = k_spin_lock(&lock);
    bool accept = !rc && offered && !peer && live();
    offered = false;
    if (accept) {
        last = k_uptime_get_32();
        peer = bt_conn_ref(conn);
        if (++epoch == 0) ++epoch;
        rx.size = 0;
        stats_len=0;
        memset(reply, 0, sizeof(reply));
    }
    k_spin_unlock(&lock, key);
    if (!accept) {
        bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        k_work_reschedule(&resume_work,K_SECONDS(2));
    } else k_work_reschedule(&timeout_work,K_MSEC(WINDOW_MS));
}
static void disconnected(struct bt_conn *conn, uint8_t reason) {
    ARG_UNUSED(reason);
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool ours = conn == peer;
    if (ours) {
        peer = NULL;
        rx.size = 0;
        stats_len=0;
        memset(reply, 0, sizeof(reply));
    }
    k_spin_unlock(&lock, key);
    if (ours) {
        bt_conn_unref(conn);
        k_work_cancel_delayable(&timeout_work);
        k_work_reschedule(&resume_work,K_MSEC(900));
    }
}
BT_CONN_CB_DEFINE(velvet_link_callbacks) = {.connected=connected, .disconnected=disconnected};

static void process(void *a, void *b, void *c) {
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    struct request req;
    for (;;) {
        k_msgq_get(&velvet_link_requests, &req, K_FOREVER);
        static uint8_t result[256];
        memset(result,0,sizeof(result));
        k_spinlock_key_t key = k_spin_lock(&lock);
        bool valid = peer && req.epoch == epoch && live();
        k_spin_unlock(&lock, key);
        unsigned size=0;
        if(valid&&req.len==9){
            extern unsigned velvet_usage_call(const uint8_t *,uint8_t *,uint32_t);
            size=velvet_usage_call(req.data,result,req.epoch);
        }else if (valid) velvet_web_phone_call(req.data, req.len, result, req.epoch);
        key = k_spin_lock(&lock);
        if (peer && req.epoch == epoch && live()){
            if(size){memcpy(stats_reply,result,size);stats_len=size;}
            else memcpy(reply,result,sizeof(reply));
        }
        busy = false;
        k_spin_unlock(&lock, key);
    }
}
K_THREAD_DEFINE(velvet_link_worker, 2304, process, NULL, NULL, NULL,
                K_PRIO_PREEMPT(CONFIG_NUM_PREEMPT_PRIORITIES-1), 0, 0);

static ssize_t read_reply(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
                          uint16_t len, uint16_t offset) {
    uint8_t snapshot[VLINK_SIZE];
    k_spinlock_key_t key = k_spin_lock(&lock);
    bool allowed = conn == peer && live();
    if (allowed) memcpy(snapshot, reply, sizeof(reply));
    k_spin_unlock(&lock, key);
    if (!allowed) return BT_GATT_ERR(BT_ATT_ERR_AUTHORIZATION);
    return bt_gatt_attr_read(conn, attr, buf, len, offset, snapshot, sizeof(snapshot));
}
static ssize_t write_request(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                             const void *buf, uint16_t len, uint16_t offset, uint8_t flags) {
    ARG_UNUSED(attr);
    if (offset || flags) return BT_GATT_ERR(BT_ATT_ERR_NOT_SUPPORTED);
    struct request req = {0};
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (conn != peer || !live() || busy) {
        k_spin_unlock(&lock, key);
        return BT_GATT_ERR(BT_ATT_ERR_AUTHORIZATION);
    }
    int n = vlink_feed(&rx, buf, len);
    memset(reply, 0, sizeof(reply));
    if (n > 0) {
        busy = true;
        req.epoch = epoch;
        req.len = n;
        memcpy(req.data, rx.buf, n);
        last = k_uptime_get_32();
    }
    k_spin_unlock(&lock, key);
    if (n < 0) return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    if (n && k_msgq_put(&velvet_link_requests, &req, K_NO_WAIT)) {
        key = k_spin_lock(&lock);
        busy = false;
        k_spin_unlock(&lock, key);
        return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES);
    }
    return len;
}
/* A GATT callback may run on the same Bluetooth thread that must receive
 * the left hand's reply. Never wait for the relay here. A 12-byte pending
 * reply is shorter than the smallest ATT Read payload. */
static ssize_t read_stats(struct bt_conn *conn,const struct bt_gatt_attr *attr,
                          void *buf,uint16_t len,uint16_t offset){
    ARG_UNUSED(attr);
    k_spinlock_key_t key=k_spin_lock(&lock);
    ssize_t n=BT_GATT_ERR(BT_ATT_ERR_AUTHORIZATION);
    if(conn==peer&&live()&&stats_len){
        if(offset>stats_len)n=BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
        else {
            n=MIN(len,stats_len-offset);
            memcpy(buf,stats_reply+offset,n);
            last=k_uptime_get_32();
        }
    }
    k_spin_unlock(&lock,key);
    return n;
}
static ssize_t write_stats(struct bt_conn *conn,const struct bt_gatt_attr *attr,
                          const void *buf,uint16_t len,uint16_t offset,uint8_t flags){
    ARG_UNUSED(attr);
    const uint8_t *p=buf;
    if(offset||flags||len!=9||p[0]!=1||!us_clock_ok(sys_get_le16(p+3),sys_get_le32(p+5)))
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    struct request req={.len=9};
    k_spinlock_key_t key=k_spin_lock(&lock);
    if(conn!=peer||!live()||busy){
        k_spin_unlock(&lock,key);
        return BT_GATT_ERR(BT_ATT_ERR_AUTHORIZATION);
    }
    memset(stats_reply,0,12);memcpy(stats_reply,p,3);stats_len=12;
    bool enqueue=stats_granted;
    stats_reply[3]=enqueue?US_PENDING:1;
    if(enqueue){
        req.epoch=epoch;
        memcpy(req.data,p,9);
        busy=true;last=k_uptime_get_32();
    }
    k_spin_unlock(&lock,key);
    if(enqueue&&k_msgq_put(&velvet_link_requests,&req,K_NO_WAIT)){
        key=k_spin_lock(&lock);busy=false;stats_len=0;k_spin_unlock(&lock,key);
        return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES);
    }
    return len;
}
/* Keep the existing keyboard services first so their handles remain stable. */
BT_GATT_SERVICE_DEFINE(zz_velvet_phone,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(VELVET_LINK_UUID(0))),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(VELVET_LINK_UUID(1)),
        BT_GATT_CHRC_WRITE | BT_GATT_CHRC_READ,
        BT_GATT_PERM_WRITE_ENCRYPT | BT_GATT_PERM_READ_ENCRYPT, read_reply, write_request, NULL),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(VELVET_LINK_UUID(2)),
        BT_GATT_CHRC_WRITE | BT_GATT_CHRC_READ,
        BT_GATT_PERM_WRITE_ENCRYPT | BT_GATT_PERM_READ_ENCRYPT, read_stats, write_stats, NULL));
