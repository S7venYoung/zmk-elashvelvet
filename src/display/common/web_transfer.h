/* SPDX-License-Identifier: MIT */
#pragma once
#include "web_theme.h"

#define VT_ESB_CHUNK 12u
#define VT_STEP_MS 40u
#define VT_IDLE_MS 500u
#define VT_SAVE_IDLE_MS 2000u
#define VT_LEASE_MS 3000u
struct vt_activity { uint32_t held[4], changed; bool seen; };
static inline void vt_key(struct vt_activity *a,unsigned pos,bool down,uint32_t now) {
    if (pos>=128) return;
    if (down) a->held[pos/32]|=UINT32_C(1)<<(pos%32);
    else a->held[pos/32]&=~(UINT32_C(1)<<(pos%32));
    a->seen=true; a->changed=now;
}
static inline bool vt_idle(const struct vt_activity *a,uint32_t now,unsigned ms) {
    return !(a->held[0]|a->held[1]|a->held[2]|a->held[3]) &&
           (!a->seen || (uint32_t)(now-a->changed)>=ms);
}
/* Restrict the reverse channel to Velvet's two pipes. Keep Pad untouched. */
static inline bool vt_target(const uint8_t *p,unsigned n,unsigned side) {
    return n>=VT_HEADER && n<=VT_HEADER+VT_ESB_CHUNK && side<2 &&
           !memcmp(p,"VT\1",3) && p[4]==side && p[3]<=VT_SELECT;
}
