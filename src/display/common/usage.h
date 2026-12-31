/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stddef.h>
#include "../../../velvet/dual/policy.h"
#include "../../velvet_wpm.h"

#define US_DAYS 14u
#define US_KEYS 32u
#define US_OP 7
#define US_MAGIC 0x31535556u
#define US_SLOT 2048u
#define US_META 255
#define US_REQ 21
#define US_BODY 12
#define US_PIECES 11
#define US_PENDING 126
struct us_day { uint32_t count[US_KEYS]; uint16_t day, estimated; };
struct us_log {
    uint32_t magic, serial;
    struct us_day days[US_DAYS];
    uint32_t pending[US_KEYS];
    uint32_t crc;
};
_Static_assert(sizeof(struct us_log)<=US_SLOT,"usage record exceeds slot");
static inline int us_key(unsigned pos, unsigned side) {
    if (velvet_position_side(pos)!=(int)side) return -1;
    int n=0;
    for (unsigned i=0;i<pos;i++) if (velvet_position_side(i)==(int)side) n++;
    return n;
}
static inline bool us_valid(const struct us_log *log) {
    return log->magic==US_MAGIC && log->crc==velvet_crc32((const uint8_t *)log,offsetof(struct us_log,crc));
}
static inline struct us_day *us_bucket(struct us_log *log, uint16_t day) {
    struct us_day *b=&log->days[day%US_DAYS];
    if (b->day!=day) {
        memset(b,0,sizeof(*b));
        b->day=day;
    }
    return b;
}
static inline uint32_t us_add(uint32_t a,uint32_t b) {
    return b>UINT32_MAX-a?UINT32_MAX:a+b;
}
static inline bool us_merge(struct us_log *log,uint16_t day,bool estimate) {
    bool changed=false;
    for (unsigned k=0;k<US_KEYS;k++) {
        if (!log->pending[k]) continue;
        struct us_day *b=us_bucket(log,day);
        b->count[k]=us_add(b->count[k],log->pending[k]);
        b->estimated|=estimate;
        log->pending[k]=0;
        changed=true;
    }
    return changed;
}
static inline void us_mask(const struct us_log *log,uint16_t today,uint16_t *days,uint16_t *estimated) {
    *days=*estimated=0;
    for (unsigned i=0;i<US_DAYS;i++) {
        uint16_t d=today-i;
        const struct us_day *b=&log->days[d%US_DAYS];
        if (b->day!=d) continue;
        *days|=1u<<i;
        if (b->estimated) *estimated|=1u<<i;
    }
}
static inline bool us_clock_ok(uint16_t day,uint32_t seconds) {
    return day>=19000 && day<47000 && seconds<86400;
}
static inline int us_index(uint16_t mask,unsigned index) {
    for(int bit=0;bit<(int)US_DAYS;bit++)
        if((mask&(1u<<bit)) && index--==0)return bit;
    return -1;
}
