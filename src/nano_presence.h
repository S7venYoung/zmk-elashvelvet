/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/* Private 16-bit service data, little-endian 0xffff + 'VN' + CE + version.
 * With AD overhead this uses the last 8 bytes beside HID/BAS and Velvet46.
 * Keep the manufacturer field exclusively for the Cube telemetry protocol. */
#define VELVET_NANO_MARKER 0xff, 0xff, 0x56, 0x4e, 0xce, 0x01
static inline bool velvet_is_nano_marker(const uint8_t *data, unsigned size) {
    static const uint8_t marker[] = {VELVET_NANO_MARKER};
    return size == sizeof(marker) && !memcmp(data, marker, sizeof(marker));
}
