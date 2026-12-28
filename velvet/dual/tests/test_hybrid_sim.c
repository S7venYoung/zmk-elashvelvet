/* SPDX-License-Identifier: MIT
 * Host simulation test for codex/hybrid-ble-standalone:
 * verifies partition layouts, left/right selectors, hybrid auto-switching,
 * and hold semantics without needing hardware.
 */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../policy.h"
#include "../link.h"
#include "../auto.h"
#include "../left_layout.h"
#include "../handoff.h"

/* Simulate left_esb (link.c) select_host decision for switching to Slot B. */
static bool left_esb_should_boot_ble(bool ready, bool target_is_host,
                                     bool host_live, bool nano_linked,
                                     bool keys_busy, uint32_t elapsed_ms,
                                     uint32_t lost_ms) {
    enum velvet_route_step step = velvet_route_step(ready, target_is_host, host_live,
                                                    nano_linked, elapsed_ms, lost_ms);
    if (!ready && step == ROUTE_START_HOST) return true;
    if (ready && !target_is_host && step == ROUTE_RETARGET && !keys_busy) return true;
    return false;
}

int main(void) {
    /* 1. Verify left dual-image layout partitions are contiguous and non-overlapping. */
    assert(VELVET_LEFT_SELECTOR_START == 0x26000);
    assert(VELVET_LEFT_SELECTOR_META == 0x26f00);
    assert(VELVET_LEFT_SLOT_A_START == 0x27000);
    assert(VELVET_LEFT_SLOT_A_LIMIT == VELVET_LEFT_SLOT_B_START);
    assert(VELVET_LEFT_SLOT_A_LIMIT - VELVET_LEFT_SLOT_A_START == 400u * 1024u);
    assert(VELVET_LEFT_SLOT_B_LIMIT == VELVET_LEFT_SLOT_B_NVS);
    assert(VELVET_LEFT_SLOT_B_LIMIT - VELVET_LEFT_SLOT_B_START == 368u * 1024u);
    assert(VELVET_LEFT_SLOT_B_NVS + 0x4000u == VELVET_LEFT_MODE_JOURNAL);
    assert(VELVET_LEFT_MODE_JOURNAL + VELVET_LEFT_PAGE_SIZE == VELVET_LEFT_SLOT_A_NVS);
    assert(VELVET_LEFT_SLOT_A_NVS + 0x8000u == 0xf4000u);

    /* 2. Verify right dual-image layout + keymap_sync page are intact. */
    assert(VELVET_SLOT_A_LIMIT == VELVET_SLOT_B_START);
    assert(VELVET_SLOT_B_LIMIT == VELVET_SYNC_START);
    assert(VELVET_SYNC_START + 0x5000u == VELVET_SLOT_B_NVS);
    assert(VELVET_SLOT_B_NVS + 0x4000u == VELVET_MODE_JOURNAL);
    assert(VELVET_MODE_JOURNAL + VELVET_PAGE_SIZE == VELVET_SLOT_A_NVS);

    /* 3. Left ESB -> Left BLE handoff. */
    assert(!left_esb_should_boot_ble(false, false, false, false, false, 500, 0));
    assert(left_esb_should_boot_ble(false, false, true, false, false, 500, 0));
    /* Never switch while a key is held. */
    assert(!left_esb_should_boot_ble(true, false, true, false, true, 9000, 9000));
    /* Switch once Nano is lost and host beacon is live and keys released. */
    assert(left_esb_should_boot_ble(true, false, true, false, false, 9000, 9000));
    /* Follow a live standalone right host immediately once keys are released,
     * even while Nano is still plugged in (matches velvet_choose_host contract). */
    assert(!left_esb_should_boot_ble(true, false, false, true, false, 9000, 0));
    assert(left_esb_should_boot_ble(true, false, true, true, false, 3000, 0));

    /* 4. Left BLE -> Left ESB handoff. */
    /* Connected to standalone host: never return to ESB even if Nano is heard. */
    assert(!velvet_left_fallback(true, true, true, 1000, 0, 20000));
    /* Disconnected and Nano heard: return to ESB immediately. */
    assert(velvet_left_fallback(false, true, true, 1000, 1000, 2000));
    /* Beacon lease and disconnect grace must both expire. */
    assert(!velvet_left_fallback(false, false, true, 21000, 1000, 30999));
    assert(velvet_left_fallback(false, false, true, 21000, 1000, 31000));
    assert(!velvet_left_fallback(false, false, false, 0, 1000, 26000));
    assert(velvet_left_fallback(false, false, false, 0, 1000, 26001));
    assert(velvet_left_fallback(false, false, false, 0, UINT32_MAX - 25000u, 0));

    /* Reject other events, unknown versions, other slots and wrong lengths. */
    const uint8_t request[] = {1, 0, 0};
    assert(velvet_nano_requested("velvet.nano", request, 2));
    assert(!velvet_nano_requested("dashboard", request, 2));
    assert(!velvet_nano_requested("velvet.nano", (uint8_t[]){2, 0}, 2));
    assert(!velvet_nano_requested("velvet.nano", (uint8_t[]){1, 1}, 2));
    assert(!velvet_nano_requested("velvet.nano", request, 1));
    assert(!velvet_nano_requested("velvet.nano", request, 3));
    assert(!velvet_nano_requested("velvet.nano", NULL, 2));
    assert(!velvet_nano_requested(NULL, request, 2));

    /* 5. Right host auto-return policy (pure BLE host). */
    assert(velvet_presence(false, true) == VELVET_GO_DONGLE);
    assert(velvet_presence(false, false) == VELVET_STAY);
    assert(velvet_presence(true, true) == VELVET_STAY);   /* manual hold wins */
    assert(velvet_presence(true, false) == VELVET_STAY);

    /* 6. Left selector vector + CRC validation on both Slot A and Slot B. */
    assert(velvet_vector_valid(0x20040000, 0x27009, VELVET_LEFT_SLOT_A_START, VELVET_LEFT_SLOT_A_LIMIT));
    assert(!velvet_vector_valid(0x20040000, 0x8b001, VELVET_LEFT_SLOT_A_START, VELVET_LEFT_SLOT_A_LIMIT));
    assert(velvet_vector_valid(0x20040000, 0x8b009, VELVET_LEFT_SLOT_B_START, VELVET_LEFT_SLOT_B_LIMIT));
    assert(!velvet_vector_valid(0x20040000, 0x27009, VELVET_LEFT_SLOT_B_START, VELVET_LEFT_SLOT_B_LIMIT));

    /* 7. Mode journal tear protection (both left and right). */
    uint32_t j[6]; memset(j, 0xff, sizeof(j));
    assert(velvet_read_mode(j, 6) == 0); /* erased -> Dongle/ESB default */
    j[0] = VELVET_MODE_MAGIC | 1;        /* torn write */
    assert(velvet_read_mode(j, 6) == 0);
    j[1] = ~j[0];                        /* valid BLE standalone */
    assert(velvet_read_mode(j, 6) == 1 && !(velvet_read_record(j, 6) & VELVET_MODE_HOLD));
    j[2] = VELVET_MODE_MAGIC | 1 | VELVET_MODE_HOLD; j[3] = ~j[2];
    assert(velvet_read_mode(j, 6) == 1 && (velvet_read_record(j, 6) & VELVET_MODE_HOLD));
    j[4] = VELVET_MODE_MAGIC; j[5] = ~j[4];
    assert(velvet_read_mode(j, 6) == 0);

    puts("Hybrid dual-mode simulation PASSED (layouts, ESB<->BLE handoff, hold, selectors, journal)");
    return 0;
}
