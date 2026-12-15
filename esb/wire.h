// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { LEFT_ID, RIGHT_ID, PAD_ID, PEERS };
enum { STATE = 1, HALF, DISPLAY_ACK, DASHBOARD, LAYER };
#define LINK_VERSION 0xE1
#define KEY_BYTES 10
#define LINK_TIMEOUT_MS 700
/* No compiler-dependent bit fields, pointers, or ZMK unions on air. */
struct frame {
    uint8_t version, source, kind, serial, data[24];
};
struct peer {
    uint8_t keys[KEY_BYTES], serial;
    uint32_t last;
    bool live;
};
static inline bool owns_key(unsigned id, unsigned pos) {
    if (pos >= 61) return id == PAD_ID && pos < 77;
    /* 12 + 13 + 13 + 13 + 10 positions, right columns start at RC(row,7). */
    bool right = pos < 12 ? pos >= 6 : pos < 51 ? (pos - 12) % 13 >= 7 : pos >= 56;
    return id == (right ? RIGHT_ID : LEFT_ID);
}
static inline bool expired(const struct peer *p, uint32_t now) {
    return p->live && (uint32_t)(now - p->last) >= LINK_TIMEOUT_MS;
}
static inline bool accept_state(struct peer *p, const struct frame *f, uint32_t now) {
    if (f->version != LINK_VERSION || f->kind != STATE || f->source >= PEERS) return false;
    for (unsigned i = 0; i < KEY_BYTES * 8; i++)
        if ((f->data[i / 8] & (1u << (i % 8))) && !owns_key(f->source, i)) return false;
    uint8_t delta = f->serial - p->serial;
    if (p->live && !expired(p, now) && (!delta || delta >= 128)) return false;
    p->serial = f->serial;
    p->last = now;
    p->live = true;
    return true;
}
