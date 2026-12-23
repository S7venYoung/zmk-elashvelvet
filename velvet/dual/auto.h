/* SPDX-License-Identifier: MIT
 * Automatic choice between Dongle and standalone mode on the right half.
 * Pure decisions only, so they can be tested on a computer. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Dongle image: a key was pressed while the Nano has been silent this long.
 * Longer before the first link, because the search may still be running. */
#define VELVET_LINK_LOST_MS 6000u
#define VELVET_LINK_NEVER_MS 10000u
/* The key itself wakes a sleeping link, so look again before leaving. */
#define VELVET_FALLBACK_CONFIRM_MS 1500
static inline bool velvet_dongle_lost(bool linked_once, uint32_t now, uint32_t last_ok) {
    return (uint32_t)(now - last_ok) >= (linked_once ? VELVET_LINK_LOST_MS : VELVET_LINK_NEVER_MS);
}

/* Standalone image: the Nano broadcasts this frame only while a running
 * computer uses it over USB. See src/scanner_payload.c. */
static inline bool velvet_is_nano_frame(const uint8_t *data, unsigned size) {
    static const uint8_t header[] = {0xff, 0xff, 0xab, 0xce, 1};
    return size == 17 && !memcmp(data, header, sizeof(header));
}

/* "hold" means standalone was chosen by hand, or the Nano was never reachable.
 * Stay there until the Nano has gone away once, then follow it again. */
#define VELVET_ABSENT_SCANS 3
enum velvet_presence_step { VELVET_STAY, VELVET_RELEASE_HOLD, VELVET_GO_DONGLE };
static inline enum velvet_presence_step velvet_presence(uint8_t *misses, bool hold, bool heard) {
    if (heard) {
        *misses = 0;
        return hold ? VELVET_STAY : VELVET_GO_DONGLE;
    }
    if (*misses < VELVET_ABSENT_SCANS) ++*misses;
    return hold && *misses == VELVET_ABSENT_SCANS ? VELVET_RELEASE_HOLD : VELVET_STAY;
}

/* Implemented by mode_switch.c. */
void velvet_auto_go_dongle(void);
void velvet_auto_release_hold(void);
bool velvet_mode_held(void);
