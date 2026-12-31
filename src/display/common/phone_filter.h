/* SPDX-License-Identifier: MIT */
/* Included in the ATT server only on the two hosts. Zephyr shares one
 * attribute database between identities. Apply the same visibility rule to
 * discovery, exact-handle reads/writes and queued writes. */
#include "phone_uuid.h"
struct velvet_view {
    bt_gatt_attr_func_t callback;
    void *data;
    uint16_t first;
    bool visible;
};
static uint8_t velvet_visit(const struct bt_gatt_attr *attr, uint16_t handle, void *data) {
    struct velvet_view *v = data;
    if (!bt_uuid_cmp(attr->uuid, BT_UUID_GATT_PRIMARY)) {
        const struct bt_uuid *svc = attr->user_data;
        v->visible = !bt_uuid_cmp(svc, BT_UUID_GAP) || !bt_uuid_cmp(svc, BT_UUID_GATT) ||
                     !bt_uuid_cmp(svc, BT_UUID_DECLARE_128(VELVET_LINK_UUID(0)));
    } else if (!bt_uuid_cmp(attr->uuid, BT_UUID_GATT_SECONDARY)) {
        v->visible = false;
    }
    if (handle >= v->first && v->visible) return v->callback(attr, handle, v->data);
    return BT_GATT_ITER_CONTINUE;
}
static void velvet_foreach(struct bt_conn *conn, uint16_t start, uint16_t end,
                           bt_gatt_attr_func_t cb, void *data) {
    if (conn->id == BT_ID_DEFAULT) {
        bt_gatt_foreach_attr(start, end, cb, data);
        return;
    }
    /* A read may start within a service. Determine its owner first. */
    struct velvet_view v = {.callback = cb, .data = data, .first = start};
    bt_gatt_foreach_attr(1, end, velvet_visit, &v);
}
