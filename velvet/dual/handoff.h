/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* One encrypted split write even at ATT MTU 23. No arbitrary slot selection. */
#define VELVET_NANO_EVENT "velvet.nano"
static const uint8_t velvet_nano_request[] = {1, 0}; /* protocol version, ESB slot */
#define VELVET_NANO_SENDS 3u
#define VELVET_NANO_INTERVAL_MS 180u
/* Let the right stop advertising before the left ESB image scans for it. */
#define VELVET_NANO_LEFT_MS 850u

static inline bool velvet_nano_requested(const char *name, const uint8_t *data, size_t size) {
    return name && !strcmp(name, VELVET_NANO_EVENT) && data &&
           size == sizeof(velvet_nano_request) && !memcmp(data, velvet_nano_request, size);
}

/* Lost notification, old firmware or unexpected disconnect. */
static inline bool velvet_left_fallback(bool connected, bool nano_seen, bool host_seen,
                                        uint32_t host_last_ms, uint32_t disc_ms, uint32_t now) {
    bool host_alive = host_seen && (uint32_t)(now - host_last_ms) < 10000u;
    return !connected && (nano_seen || (!host_alive && (uint32_t)(now - disc_ms) > 25000u));
}
