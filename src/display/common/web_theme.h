/* SPDX-License-Identifier: MIT */
#pragma once
#include <string.h>
#include "dashboard_debug.h"
#include "../../../velvet/dual/policy.h"

/* One side per record. Pixel masks use the editor's 96x68, MSB-first canvas. */
#define VT_FRAME 816u
#define VT_LAYOUT 16u
#define VT_MAX (VT_LAYOUT + 4 * VT_FRAME)
#define VT_HEADER 11u
#define VT_CHUNK 40u
#define VT_REPLY 16u
#define VT_MAGIC 0x31545756u
#define VT_EVENT "vt1"
#define VT_ACK "vta"
/* VT_PICK is handled by the host only. Never forward it to either panel. */
enum vt_command { VT_INFO, VT_BEGIN, VT_DATA, VT_CHECK, VT_COMMIT, VT_SELECT, VT_PICK };
enum vt_result { VT_OK, VT_INVALID, VT_SEQUENCE, VT_CORRUPT, VT_STORAGE, VT_LINK, VT_TRANSPORT, VT_SETTING, VT_BUSY, VT_MISSING };
struct vt_record {
    uint32_t magic, generation, size, crc;
    uint8_t data[VT_MAX];
};
struct vt_upload {
    struct vt_record record;
    uint16_t received;
};
static inline bool vt_size(unsigned n) {
    return n >= VT_LAYOUT + VT_FRAME && n <= VT_MAX && (n - VT_LAYOUT) % VT_FRAME == 0;
}
static inline bool vt_layout(const uint8_t *p, unsigned n, unsigned side) {
    static const uint8_t widths[] = {60,34,23,60}, heights[] = {14,13,13,18};
    if (!vt_size(n) || p[0] != 1 || p[1] != side || p[2] > 3 ||
        n != VT_LAYOUT + p[3] * VT_FRAME || !p[6] || p[6] > 96 || !p[7] || p[7] > 68 ||
        p[4] + p[6] > 160 || p[5] + p[7] > 68) return false;
    for (unsigned i=0; i<4; i++) {
        unsigned x=p[8+2*i], y=p[9+2*i];
        if (x != 255 && (x+widths[i]>160 || y+heights[i]>68)) return false;
    }
    return true;
}
static inline bool vt_valid(const struct vt_record *r, unsigned side) {
    return r && r->magic == VT_MAGIC && vt_layout(r->data,r->size,side) &&
           velvet_crc32(r->data,r->size)==r->crc;
}
static inline const struct vt_record *vt_latest(const struct vt_record *a,
                                                const struct vt_record *b, unsigned side) {
    if (!vt_valid(a,side)) return vt_valid(b,side) ? b : NULL;
    return vt_valid(b,side) && (int32_t)(b->generation-a->generation)>0 ? b : a;
}
/* The offset is total length for BEGIN/CHECK/COMMIT. Repeating a packet
 * after a lost acknowledgement must not append twice or erase again. */
static inline int vt_stage(struct vt_upload *u, const uint8_t *p, unsigned len, unsigned side) {
    if (len<VT_HEADER || len>VT_HEADER+VT_CHUNK || memcmp(p,"VT\1",3) || p[4]!=side ||
        (p[3]!=VT_DATA && len!=VT_HEADER)) return VT_INVALID;
    unsigned pos=p[9] | ((unsigned)p[10]<<8), n=len-VT_HEADER;
    uint32_t crc=dash_debug_u32(p+5);
    struct vt_record *r=&u->record;
    if (p[3]==VT_INFO) return VT_OK;
    if (p[3]==VT_BEGIN) {
        if (!vt_size(pos)) return VT_INVALID;
        r->magic=VT_MAGIC; r->crc=crc; r->size=pos; u->received=0;
        return VT_OK;
    }
    if (!vt_size(r->size) || r->crc!=crc) return VT_SEQUENCE;
    if (p[3]==VT_DATA) {
        if (!n || pos+n>r->size || pos>u->received) return VT_SEQUENCE;
        if (pos<u->received)
            return pos+n<=u->received && !memcmp(r->data+pos,p+VT_HEADER,n) ? VT_OK : VT_SEQUENCE;
        memcpy(r->data+pos,p+VT_HEADER,n); u->received+=n;
        return VT_OK;
    }
    if (p[3]!=VT_CHECK && p[3]!=VT_COMMIT) return VT_INVALID;
    if (pos!=r->size || pos!=u->received) return VT_SEQUENCE;
    return vt_valid(r,side) ? VT_OK : VT_CORRUPT;
}
