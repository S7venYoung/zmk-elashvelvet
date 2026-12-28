#!/usr/bin/env python3
"""Patch the pinned Prospector sender for the RAM-constrained USB dongle."""
from pathlib import Path
import sys

def patch(source):
    if 'VELVET_NANO_SINGLE_ADVERTISER' in source:
        raise ValueError("Nano scanner patch already installed")
    changes = [
        ('#include <zmk/activity.h>',
         '#include <zmk/activity.h>\n#include "scanner_payload.h"\n'
         '#define VELVET_NANO_SINGLE_ADVERTISER 1'),
        ('#define NAME_ADV_INTERVAL_IDLE     1  // Every cycle when idle (30s interval)',
         '#define NAME_ADV_INTERVAL_IDLE     10  // Keep status packets flowing when idle'),
        ('static struct bt_data zmk_ad_restore[] = {', '''static struct bt_data zmk_ad_restore[] = {
    BT_DATA_BYTES(BT_DATA_SVC_DATA16, VELVET_NANO_MARKER),'''),
        ('static void adv_work_handler(struct k_work *work) {', '''
/* DYA velvet_display 08 02, bytes 56..75. Success is controller
 * acceptance, not proof of over-the-air reception. */
static atomic_t nano_ticks, nano_ready, nano_accepted, nano_path, nano_result;
void velvet_nano_adv_snapshot(uint32_t out[5]);
void velvet_nano_adv_snapshot(uint32_t out[5]) {
    out[0] = atomic_get(&nano_ticks);
    out[1] = atomic_get(&nano_ready);
    out[2] = atomic_get(&nano_accepted);
    out[3] = atomic_get(&nano_path);
    out[4] = atomic_get(&nano_result);
}
static void nano_adv_result(int path, int err) {
    atomic_set(&nano_path, path);
    atomic_set(&nano_result, err);
    if (!err) atomic_inc(&nano_accepted);
}
static void adv_work_handler(struct k_work *work) {
    atomic_inc(&nano_ticks);'''),
        ('            if (err == -EAGAIN || err == -EINVAL) {', '''            nano_adv_result(2, err);
            if (err == -EAGAIN || err == -EINVAL) {'''),
        ('            if (!zmk_adv_was_active) {', '''            nano_adv_result(1, err);
            if (!zmk_adv_was_active) {'''),
        ('        } else {\n            LOG_WRN("📡 Piggyback update error: %d", err);', '''            nano_adv_result(3, err);
        } else {
            nano_adv_result(1, err);
            LOG_WRN("📡 Piggyback update error: %d", err);'''),
        ('    const bool split_ready = prospector_split_fully_connected();', '''
    /* The ESB receiver has no BLE split links to wait for. The BLE-only
     * burst gate would discard every other payload on silent ticks, which
     * can suppress the alternating Nano presence frame indefinitely. */
    const bool split_ready = IS_ENABLED(CONFIG_ZMK_SPLIT_ESB) ||
                             prospector_split_fully_connected();'''),
        ('    build_manufacturer_payload();', '''
    /* Give USB enumeration and the short-replug recovery path priority.
     * This is a USB-powered dongle: no status broadcasting before HID is ready.
     * Every path into this worker, including event-triggered updates, is gated.
     */
    if (k_uptime_get() < 15000 || !zmk_usb_is_hid_ready()) {
        k_work_reschedule(&adv_work, K_SECONDS(1));
        return;
    }

    atomic_inc(&nano_ready);
    build_manufacturer_payload();
    size_t payload_size;
    const uint8_t *payload = velvet_scanner_payload(
        (const uint8_t *)&manufacturer_data, sizeof(manufacturer_data),
        manufacturer_data.keyboard_id, &payload_size);
    prospector_ad[1].data = payload;
    prospector_ad[1].data_len = payload_size;
#if defined(BT_LE_ADV_OPT_FORCE_NAME_IN_AD)
    piggyback_sd[0].data = payload;
    piggyback_sd[0].data_len = payload_size;
#endif
'''),
    ]
    for old, new in changes:
        if source.count(old) != 1:
            raise ValueError("Unexpected upstream sender structure: " + old[:80])
        source = source.replace(old, new, 1)
    return source

if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.write_text(patch(path.read_text()))
    print("Installed single-advertiser Nano scanner patch")
