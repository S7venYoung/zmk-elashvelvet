/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static inline bool velvet_legacy_host_name(const char *name) {
    return name && strcmp(name, "Velvet46 Right") == 0;
}
/* Discovery only: the actual split GATT service remains the ZMK service. */
#define VELVET_HOST_BEACON_UUID \
    0x8a,0x61,0x47,0xb0,0x24,0x99,0x4f,0x82,0x9a,0xe1,0x5b,0xc7,0x11,0x6e,0x40,0x01
#define VELVET_LEFT_HOST_UUID \
    0x8a,0x61,0x47,0xb0,0x24,0x99,0x4f,0x82,0x9a,0xe1,0x5b,0xc7,0x11,0x6e,0x40,0x02
#define VELVET_HOST_LEASE_MS 6000u
static inline bool velvet_host_live(bool seen, uint32_t last, uint32_t now) {
    return seen && (uint32_t)(now - last) < VELVET_HOST_LEASE_MS;
}
/* Do not abandon a working right-host connection on a missed beacon. */
static inline unsigned velvet_choose_host(unsigned current, bool live, bool connected) {
    if (live) return 1;
    return current == 1 && connected ? 1 : 0;
}
void velvet_link_start(void);
uint8_t velvet_left_identity(void);
int velvet_left_select_identity(uint8_t identity);
