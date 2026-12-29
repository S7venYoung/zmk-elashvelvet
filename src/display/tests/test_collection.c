/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../themes/collection/render.h"

static void draw(uint8_t *p, struct cat_status s, unsigned id, unsigned frame) {
    uint8_t other[PANEL_BYTES];
    memset(p, 0, PANEL_BYTES);
    memset(other, 0xff, sizeof(other));
    collection_render(p, s, id, frame);
    collection_render(other, s, id, frame);
    assert(memcmp(p, other, PANEL_BYTES) == 0); /* Completely replaces previous screen. */
}

int main(int argc, char **argv) {
    (void)argv;
    uint8_t p[PANEL_BYTES], previous[PANEL_BYTES];
    for (unsigned id = 2; id <= DASH_BUILTIN_MAX; ++id) {
        struct cat_status s = {.mode=CAT_NANO, .output=DASH_OUTPUT_BLE, .profile=1,
            .connected=true, .battery_valid=true, .layer_valid=true,
#if defined(CONFIG_SHIELD_VELVET_LEFT)
            .battery=86,
#else
            .battery=72,
#endif
        };
        for (unsigned f = 0; f < 8; ++f) {
            draw(p, s, id, f);
            if (argc > 1) assert(fwrite(p, 1, sizeof(p), stdout) == sizeof(p));
        }
        draw(previous, s, id, 0);
        s.profile = 5;
        draw(p, s, id, 0);
        assert(memcmp(p, previous, sizeof(p)));
        s.connected = false;
        draw(previous, s, id, 0);
        s.connected = true;
        s.profile = 0; /* Invalid BLE profile must never appear as connected. */
        s.layer_valid = false;
        draw(p, s, id, 0);
        assert(!memcmp(p, previous, sizeof(p)));
        s.mode = CAT_SOLO;
        s.layer_valid = true;
        s.layer = 31;
        s.output = DASH_OUTPUT_USB;
        for (int b = 0; b <= 101; ++b) {
            s.battery = b;
            s.battery_valid = b <= 100;
            draw(p, s, id, 0);
            if (argc > 1 && b >= 100) assert(fwrite(p, 1, sizeof(p), stdout) == sizeof(p));
        }
        if (argc > 1) assert(fwrite(previous, 1, sizeof(p), stdout) == sizeof(p));
    }
    return 0;
}
