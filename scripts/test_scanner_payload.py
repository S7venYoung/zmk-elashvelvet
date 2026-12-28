#!/usr/bin/env python3
"""Compile the actual packet selector; check timing, protocol and wraparound."""
from pathlib import Path
import subprocess
import tempfile
from patch_nano_scanner_advertising import patch

# Exercise the actual patched gate with zero BLE peripherals on an ESB receiver.
sender = patch('''#include <zmk/activity.h>
#define NAME_ADV_INTERVAL_IDLE     1  // Every cycle when idle (30s interval)
static struct bt_data zmk_ad_restore[] = {
};
static void adv_work_handler(struct k_work *work) {
            if (err == -EAGAIN || err == -EINVAL) {
            if (!zmk_adv_was_active) {
        } else {
            LOG_WRN("📡 Piggyback update error: %d", err);
    build_manufacturer_payload();
    const bool split_ready = prospector_split_fully_connected();
''')
gate = sender[sender.index('    const bool split_ready ='):]
assert 'zmk_ad_restore[] = {\n    BT_DATA_BYTES(BT_DATA_SVC_DATA16, VELVET_NANO_MARKER),' in sender
early = sender[sender.index('    const int64_t boot_ms'):sender.index('    build_manufacturer_payload();')]
assert sender.index(early) < sender.index('velvet_scanner_payload(')
root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp)
    (out / "zephyr/sys").mkdir(parents=True)
    (out / "zmk").mkdir()
    (out / "zephyr/sys/util.h").write_text("")
    (out / "zmk/hid.h").write_text("""
#include <stdint.h>
struct zmk_hid_keyboard_report { struct { uint8_t modifiers; } body; };
struct zmk_hid_keyboard_report *zmk_hid_get_keyboard_report(void);
""")
    (out / "test.c").write_text(r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <zmk/hid.h>
#include "scanner_payload.h"
#define IS_ENABLED(x) (x)
#define CONFIG_ZMK_SPLIT_ESB esb
#define BT_LE_ADV_OPT_FORCE_NAME_IN_AD 1
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define K_SECONDS(s) ((s)*1000)
#define K_MSEC(ms) (ms)
static int64_t now, delay;
static int adv_work, nano_ready, full, calls, accepted, rc;
static bool hid;
static const int zmk_ad_restore[] = {1,2,3,4};
static void atomic_inc(int *n) { ++*n; }
static int64_t k_uptime_get(void) { return now; }
static bool zmk_usb_is_hid_ready(void) { return hid; }
static void k_work_reschedule(int *work, int64_t ms) { assert(work==&adv_work); delay=ms; }
static int bt_le_adv_update_data(const int *ad, size_t n, void *sd, size_t len) {
    assert(ad==zmk_ad_restore && n==4 && !sd && !len); ++calls; return rc;
}
static void nano_adv_result(int path, int err) { assert(path==4 && err==rc); if(!err) ++accepted; }
static void run_tick(bool esb) {
""" + early + r"""
    ++full;
}
static bool ble_ready;
static bool prospector_split_fully_connected(void) { return ble_ready; }
static bool continuous(bool esb) {
    (void)esb;
""" + gate + r"""
    return split_ready;
}
static struct zmk_hid_keyboard_report report = {{8}};
struct zmk_hid_keyboard_report *zmk_hid_get_keyboard_report(void) { return &report; }
void fight_telemetry_read(uint8_t wpm[2], uint8_t battery[2], uint8_t *valid) {
    wpm[0]=17; wpm[1]=24; battery[0]=0; battery[1]=75; *valid=7;
}
int main(void) {
    hid=true; now=1999; run_tick(true); assert(!calls && !full);
    hid=false; now=2000; run_tick(true); assert(!calls && !full);
    hid=true; run_tick(false); assert(!calls && !full);
    rc=-11; run_tick(true); assert(calls==1 && !accepted && !full);
    now=2999; run_tick(true); assert(calls==1 && !full);
    now=3000; rc=0; run_tick(true); assert(calls==2 && accepted==1 && !full);
    now=14999; run_tick(true); assert(calls==3 && !full && delay==1);
    now=15000; hid=false; run_tick(true); assert(!full && calls==3);
    hid=true; run_tick(true); assert(full==1 && nano_ready==4 && calls==3);
    const uint8_t marker[] = {VELVET_NANO_MARKER};
    /* Appearance + flags + HID/BAS + complete name + service data. */
    assert(4 + 3 + 6 + 2 + strlen("Velvet46") + 2 + sizeof(marker) <= 31);
    assert(velvet_is_nano_marker(marker, sizeof(marker)));
    assert(continuous(true) && !continuous(false));
    ble_ready=true; assert(continuous(false));
    uint8_t status[26] = {255,255,0xab,0xcd}, id[4] = {1,2,3,4};
    unsigned count=0, last=0, max_gap=0;
    for (unsigned tick=1; tick<=140000; ++tick) {
        size_t size;
        const uint8_t *p=velvet_scanner_payload(status,sizeof(status),id,&size);
        if (tick%2) {
            assert(size==26 && p==status && p[3]==0xcd);
            continue;
        }
        assert(size==17 && p[0]==255 && p[1]==255 && p[2]==0xab && p[3]==0xce);
        assert(p[4]==1 && p[5]==7 && !memcmp(p+6,id,4));
        assert(p[10]==17 && p[11]==24 && p[12]==0 && p[13]==75 && p[14]==8);
        assert(((unsigned)p[15] | (unsigned)p[16]<<8)==(uint16_t)count);
        ++count;
        unsigned gap=(tick-last)*500; // worst configured idle interval
        if(gap>max_gap)max_gap=gap;
        last=tick;
    }
    assert(count==70000 && max_gap==1000 && max_gap<3000);
    return 0;
}
""")
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-I"+str(out), "-I"+str(root/"src"),
                    str(root/"src/scanner_payload.c"), str(out/"test.c"),
                    "-o", str(out/"test")], check=True)
    subprocess.run([str(out/"test")], check=True)
conf=(root/"boards/shields/velvet/velvet_nano_dongle.conf").read_text()
assert "CONFIG_ZMK_STATUS_ADV_ACTIVE_INTERVAL_MS=100\n" in conf
assert "CONFIG_ZMK_STATUS_ADV_IDLE_INTERVAL_MS=500\n" in conf
assert "CONFIG_BT_EXT_ADV=n\n" in conf
print("Cube cadence: 1000ms worst idle gap; packet values and sequence wrap passed")
