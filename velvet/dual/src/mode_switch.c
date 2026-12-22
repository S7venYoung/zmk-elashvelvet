/* SPDX-License-Identifier: MIT */
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/logging/log.h>
#if IS_ENABLED(CONFIG_ZMK_STUDIO)
#include <zmk/studio/custom.h>
#include <pb_encode.h>
#endif
#include "../policy.h"
#if CONFIG_VELVET_DUAL_SLOT == 1
#include <zmk/endpoints.h>
#endif
LOG_MODULE_REGISTER(velvet_dual, CONFIG_ZMK_LOG_LEVEL);
BUILD_ASSERT(FIXED_PARTITION_OFFSET(velvet_dual_mode) == VELVET_MODE_JOURNAL);
BUILD_ASSERT(FIXED_PARTITION_OFFSET(code_partition) ==
             (CONFIG_VELVET_DUAL_SLOT ? VELVET_SLOT_B_START : VELVET_SLOT_A_START));
BUILD_ASSERT(FIXED_PARTITION_SIZE(velvet_dual_mode) == VELVET_PAGE_SIZE);
BUILD_ASSERT(FIXED_PARTITION_SIZE(storage_partition) ==
             (CONFIG_VELVET_DUAL_SLOT ? 0x4000 : 0x8000));
BUILD_ASSERT(FIXED_PARTITION_OFFSET(storage_partition) ==
             (CONFIG_VELVET_DUAL_SLOT ? VELVET_SLOT_B_NVS : VELVET_SLOT_A_NVS));
static int action, last_error;
#if IS_ENABLED(CONFIG_ZMK_STUDIO)
static uint8_t response[16];
#endif
static struct velvet_chord_state chord;
static bool image_ready(unsigned mode) {
    const struct velvet_image_table *t = (const void *)VELVET_SELECTOR_META;
    if (t->magic != VELVET_META_MAGIC || t->version != 1 || t->count != 2) return false;
    const struct velvet_image_descriptor *d = &t->image[mode];
    uint32_t base = mode ? VELVET_SLOT_B_START : VELVET_SLOT_A_START;
    uint32_t end = mode ? VELVET_SLOT_B_LIMIT : VELVET_SLOT_A_LIMIT;
    if (d->mode != mode || d->base != base || d->length < 8 || d->length > end - base) return false;
    const uint32_t *v = (const void *)base;
    return velvet_vector_valid(v[0], v[1], base, base + d->length) &&
           velvet_crc32((const void *)base, d->length) == d->crc;
}
static int store_mode(unsigned mode) {
    const struct device *flash = FIXED_PARTITION_DEVICE(velvet_dual_mode);
    if (!device_is_ready(flash)) return -ENODEV;
    uint32_t record[2] = {VELVET_MODE_MAGIC | mode, ~(VELVET_MODE_MAGIC | mode)};
    uint32_t old[2]; off_t at;
    for (at = VELVET_MODE_JOURNAL; at < VELVET_MODE_JOURNAL + VELVET_PAGE_SIZE; at += 8) {
        int err = flash_read(flash, at, old, sizeof(old));
        if (err) return err;
        if (old[0] == UINT32_MAX && old[1] == UINT32_MAX) break;
    }
    if (at == VELVET_MODE_JOURNAL + VELVET_PAGE_SIZE) {
        int err = flash_erase(flash, VELVET_MODE_JOURNAL, VELVET_PAGE_SIZE);
        if (err) return err;
        at = VELVET_MODE_JOURNAL;
    }
    int err = flash_write(flash, at, record, sizeof(record));
    if (err) return err;
    err = flash_read(flash, at, old, sizeof(old));
    return err ? err : memcmp(old, record, sizeof(old)) ? -EIO : 0;
}
static void perform_action(struct k_work *work) {
    ARG_UNUSED(work);
    int err;
    if (action == 2) {
        err = bootmode_set(BOOT_MODE_TYPE_BOOTLOADER);
    } else {
        unsigned next = CONFIG_VELVET_DUAL_SLOT ^ 1;
        err = image_ready(next) ? store_mode(next) : -ENOEXEC;
    }
    last_error = err;
    if (err) { LOG_ERR("Mode/boot request failed: %d", err); return; }
#if CONFIG_VELVET_DUAL_SLOT == 1
    zmk_endpoint_clear_reports();
#endif
    sys_reboot(SYS_REBOOT_COLD);
}
K_WORK_DELAYABLE_DEFINE(action_work, perform_action);
static void schedule_action(int requested) {
    action = requested;
    k_work_reschedule(&action_work, K_MSEC(100));
}
#if CONFIG_VELVET_DUAL_SLOT == 0 && IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
/* 6 down/up, 7 down/up. Last page is aggregate radio failures/flushes.
 * Only counts, no timing, text or event history. Snapshot with keys up. */
static atomic_t edges[6][4];
void velvet_trace(unsigned stage, unsigned col, bool down) {
    atomic_inc(&edges[stage][2 * col + !down]);
}
uint32_t velvet_trace_page(unsigned stage) {
    uint32_t word = (0xd0u + stage) << 24;
    for (unsigned i = 0; i < 4; i++) {
        word |= ((uint32_t)atomic_get(&edges[stage][i]) & 63u) << (6 * i);
    }
    return word;
}
#endif

/* Physical right top row: hold column 0, add column 5 for two seconds,
 * release both. Independent of keymap/DYA and of the wireless connection. */
__attribute__((used, noinline))
bool velvet_dual_matrix_event(uint32_t row, uint32_t col, bool pressed) {
    if (row >= 5 || col >= 6) return false;
#if CONFIG_VELVET_DUAL_SLOT == 0 && IS_ENABLED(CONFIG_ZMK_SPLIT_ESB)
    if (!row && col < 2) velvet_trace(2, col, pressed);
#endif
    if (pressed) k_work_cancel_delayable(&action_work);
    bool toggle;
    bool swallow = velvet_chord_event(&chord, row * 6 + col, pressed,
                                      k_uptime_get(), &toggle);
    if (toggle) schedule_action(1);
    return swallow;
}
#if IS_ENABLED(CONFIG_ZMK_STUDIO)
static bool encode_info(pb_ostream_t *s, const pb_field_t *f, void *const *arg) {
    ARG_UNUSED(arg);
    return pb_encode_tag_for_field(s, f) && pb_encode_varint(s, sizeof(response) + 2) &&
           pb_encode_tag(s, PB_WT_STRING, 1) && pb_encode_string(s, response, sizeof(response));
}
static bool mode_rpc(const zmk_custom_CallRequest *req, pb_callback_t *res) {
    if (req->payload.size != 2 || req->payload.bytes[0] != 8 ||
        (req->payload.bytes[1] != 1 && req->payload.bytes[1] != 2)) return false;
    if (req->payload.bytes[1] == 2) schedule_action(1);
    memset(response, 0, sizeof(response)); response[0] = 1;
#if CONFIG_VELVET_DUAL_SLOT == 1
    extern void velvet_esb_diagnostics(uint8_t *out);
    uint8_t status[7] = {0};
    velvet_esb_diagnostics(status);
    memcpy(response + 12, status, 4);
#endif
    response[1] = CONFIG_VELVET_DUAL_SLOT;
    response[2] = velvet_read_mode((const void *)VELVET_MODE_JOURNAL, VELVET_PAGE_SIZE / 4);
    sys_put_le32((uint32_t)last_error, response + 4);
    sys_put_le32(k_uptime_get_32(), response + 8);
    res->funcs.encode = encode_info; res->arg = NULL; return true;
}
static struct zmk_rpc_custom_subsystem_meta meta = {
    ZMK_RPC_CUSTOM_SUBSYSTEM_UI_URLS(), .security = ZMK_STUDIO_RPC_HANDLER_UNSECURED,
};
ZMK_RPC_CUSTOM_SUBSYSTEM(velvet_dual_mode, &meta, mode_rpc);

#endif
