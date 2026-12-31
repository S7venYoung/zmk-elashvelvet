/* SPDX-License-Identifier: MIT */
#pragma once
#include "../themes/cat/cat_l8.h"

#define PANEL_FRAME_MS 1000u
#define WIPE_STEP_MS 40u
#define WIPE_DURATION_MS (10u * WIPE_STEP_MS)

struct panel_transition {
    uint32_t started;
    uint8_t theme, front;
    bool known, active;
};

/* Only transitions between two real themes animate. Boot and routing
 * diagnostics always use the complete frame immediately. */
static inline void panel_select(struct panel_transition *t, bool known, uint8_t theme,
                                uint32_t now) {
    t->active = known && t->known && theme != t->theme;
    t->known = known;
    t->theme = theme;
    t->front = 0;
    t->started = now;
}

/* The LVGL image holds the last visible pixels, packed holds the destination.
 * Replace each 4x4 tile once, working outwards from the split. No third
 * buffer or synthetic pixels to clean up if the user switches again. */
static inline uint32_t panel_present(struct panel_transition *t, uint32_t now, bool left,
                                     const uint8_t *packed, uint8_t *gray) {
    static const uint8_t curve[] = {3, 6, 10, 15, 21, 27, 33, 38, 42, 45};
    static const uint8_t stagger[4][4] = {
        {0, 4, 1, 5}, {6, 2, 7, 3}, {1, 5, 0, 4}, {7, 3, 6, 2},
    };
    _Static_assert(sizeof(curve) * WIPE_STEP_MS == WIPE_DURATION_MS, "wipe timing");
    _Static_assert(PANEL_W == 160 && PANEL_H == 68, "wipe calibrated for 160x68");
    uint32_t age = now - t->started;
    if (!t->active || age >= WIPE_DURATION_MS) {
        t->active = false;
        cat_expand_l8(packed, gray);
        return age < PANEL_FRAME_MS ? PANEL_FRAME_MS - age : PANEL_FRAME_MS;
    }

    unsigned front = curve[age / WIPE_STEP_MS];
    for (unsigned row = 0; row < PANEL_H / 4; ++row) {
        unsigned bend = (row > 8 ? row - 8 : 8 - row) / 2;
        for (unsigned col = 0; col < PANEL_W / 4; ++col) {
            unsigned at = col + bend + stagger[row % 4][col % 4];
            if (at < t->front || at >= front) continue;
            unsigned x = left ? PANEL_W - 4 - col * 4 : col * 4;
            for (unsigned y = row * 4; y < row * 4 + 4; ++y) {
                unsigned i = y * PANEL_W + x;
                uint8_t bits = packed[i / 8] << (i % 8);
                for (unsigned k = 0; k < 4; ++k)
                    gray[i + k] = (bits & (0x80u >> k)) ? 0 : 255;
            }
        }
    }
    t->front = front;
    return WIPE_STEP_MS;
}
