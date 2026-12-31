/* SPDX-License-Identifier: MIT */
#pragma once
#include "web_theme.h"
#define VLINK_SIZE 20u
struct vlink_rx {
    uint8_t buf[VT_HEADER+VT_CHUNK], size, next;
};
/* Bit 7 starts a request, bit 6 ends it. Six-bit fragment sequence starts at 0.
 * BLE's minimum ATT MTU is enough, including the three-byte write header. */
static inline int vlink_feed(struct vlink_rx *rx,const uint8_t *p,unsigned n) {
    if (n<2 || n>VLINK_SIZE) goto invalid;
    if (p[0]&0x80) {
        rx->size=rx->next=0;
    } else if (!rx->size) goto invalid;
    if ((p[0]&0x3f)!=rx->next || rx->size+n-1>sizeof(rx->buf)) goto invalid;
    memcpy(rx->buf+rx->size,p+1,n-1);
    rx->size+=n-1;
    rx->next++;
    if (!(p[0]&0x40)) return 0;
    if (rx->size<VT_HEADER || memcmp(rx->buf,"VT\1",3) || rx->buf[3]>VT_PICK ||
        rx->buf[4]>1) goto invalid;
    int size=rx->size;
    rx->size=0;
    return size;
invalid:
    rx->size=0;
    return -1;
}
