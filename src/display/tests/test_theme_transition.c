/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../common/theme_transition.h"

static uint8_t packed[PANEL_BYTES];
static uint8_t left[CAT_L8_BYTES], right[CAT_L8_BYTES], expected[CAT_L8_BYTES];

static void test_mirrored_wipe(void) {
    struct panel_transition l = {0}, r = {0};
    uint32_t start = UINT32_MAX - 120; /* cross the uptime wrap */
    memset(packed, 0, sizeof(packed));
    panel_select(&l, true, 0, start - 1000);
    panel_select(&r, true, 0, start - 1000);
    assert(panel_present(&l, l.started, true, packed, left) == PANEL_FRAME_MS);
    assert(panel_present(&r, r.started, false, packed, right) == PANEL_FRAME_MS);
    assert(!l.active && !r.active);

    memset(packed, 0xff, sizeof(packed));
    panel_select(&l, true, 1, start);
    panel_select(&r, true, 1, start);
    unsigned previous = 0;
    for (unsigned age = 0; age < WIPE_DURATION_MS; age += WIPE_STEP_MS) {
        assert(panel_present(&l, start + age, true, packed, left) == WIPE_STEP_MS);
        assert(panel_present(&r, start + age, false, packed, right) == WIPE_STEP_MS);
        unsigned changed = 0;
        for (unsigned i = 0; i < sizeof(left); ++i) {
            unsigned reflected = (i / PANEL_W) * PANEL_W + PANEL_W - 1 - i % PANEL_W;
            assert(left[i] == right[reflected]);
            assert(left[i] == 0 || left[i] == 255);
            changed += left[i] == 0;
        }
        assert(changed > previous && changed < sizeof(left));
        if (!age) assert(right[32 * PANEL_W] == 0 && left[32 * PANEL_W] == 255);
        previous = changed;
    }
    assert(panel_present(&l, start + WIPE_DURATION_MS, true, packed, left) ==
           PANEL_FRAME_MS - WIPE_DURATION_MS);
    assert(!l.active);
    for (unsigned i = 0; i < sizeof(left); ++i) assert(left[i] == 0);
}

static void test_interruption(bool is_left) {
    struct panel_transition t = {0};
    memset(left, 255, sizeof(left));
    panel_select(&t, true, 1, 0);
    panel_select(&t, true, 2, 100);
    for (unsigned i = 0; i < PANEL_BYTES; ++i) packed[i] = (uint8_t)(i * 37u);
    cat_expand_l8(packed, expected);
    /* A late tick must paint exactly the tiles that would have accumulated. */
    panel_present(&t, 340, is_left, packed, left);
    for (unsigned i = 0; i < sizeof(left); ++i) {
        assert(left[i] == 255 || left[i] == expected[i]);
        if ((is_left ? PANEL_W - 1 - i % PANEL_W : i % PANEL_W) < 80)
            assert(left[i] == expected[i]);
    }
    memcpy(right, left, sizeof(left));
    panel_select(&t, true, DASH_THEME_MAX, 350);
    for (unsigned i = 0; i < PANEL_BYTES; ++i) packed[i] ^= 0xff;
    cat_expand_l8(packed, expected);
    assert(panel_present(&t, 350, is_left, packed, left) == WIPE_STEP_MS);
    for (unsigned i = 0; i < sizeof(left); ++i)
        assert(left[i] == right[i] || left[i] == expected[i]);
    assert(panel_present(&t, 831, is_left, packed, left) == PANEL_FRAME_MS - 481);
    assert(!t.active && memcmp(left, expected, sizeof(left)) == 0);
    panel_select(&t, true, DASH_THEME_MAX, 1350);
    assert(!t.active); /* Ordinary theme frame or status update. */
    panel_select(&t, true, 0, 1400);
    assert(t.active);
    panel_select(&t, false, 0, 1450);
    assert(!t.active); /* Lost link. */
    panel_select(&t, true, 3, 3000);
    assert(!t.active); /* Restored link. */
}

int main(void) {
    test_mirrored_wipe();
    test_interruption(false);
    test_interruption(true);
    puts("Mirrored theme transitions, interruption, timing and recovery passed");
}
