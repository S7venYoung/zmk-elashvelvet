/* Included in web_bridge.c to share the serialized split relay and ACK lane. */
#include <zephyr/sys/byteorder.h>
#include <zephyr/random/random.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
static uint32_t usage_cookie,usage_epoch,nonce;

static bool kbl_ci_eq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return false;
    }
    return *a == *b;
}
static bool kbl_ci_has(const char *s, const char *sub) {
    size_t sl = strlen(sub);
    if (!sl) return true;
    for (; *s; s++) {
        size_t i = 0;
        for (; i < sl && s[i]; i++) {
            char ca = (s[i] >= 'A' && s[i] <= 'Z') ? (char)(s[i] + 32) : s[i];
            char cb = (sub[i] >= 'A' && sub[i] <= 'Z') ? (char)(sub[i] + 32) : sub[i];
            if (ca != cb) break;
        }
        if (i == sl) return true;
    }
    return false;
}
static void velvet_encode_binding(uint32_t pos, uint8_t dst[4]) {
    memset(dst, 0, 4);
    const struct zmk_behavior_binding *b = zmk_keymap_get_layer_binding_at_idx(0, pos);
    if (!b || !b->behavior_dev) return;
    const char *n = b->behavior_dev;
    uint8_t kind = 0, mods = 0;
    uint16_t usage = 0;
    uint8_t p2_page = (uint8_t)((b->param2 >> 16) & 0xFFu);
    if (kbl_ci_eq(n, "key_press") || kbl_ci_eq(n, "kp")) {
        uint8_t page = (uint8_t)((b->param1 >> 16) & 0xFFu);
        kind = (page == 0x0Cu) ? 9u : 1u;
        mods = (uint8_t)((b->param1 >> 24) & 0xFFu);
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (kbl_ci_eq(n, "mt") || kbl_ci_eq(n, "lt") || kbl_ci_eq(n, "ltq") ||
               kbl_ci_has(n, "mod_tap") || kbl_ci_has(n, "layer_tap") ||
               (b->param2 != 0u && (p2_page == 0x07u || p2_page == 0x0Cu))) {
        if (b->param2) {
            kind = (p2_page == 0x0Cu) ? 9u : 1u;
            mods = (uint8_t)((b->param2 >> 24) & 0xFFu);
            usage = (uint16_t)(b->param2 & 0xFFFFu);
        } else {
            kind = 2u;
            usage = (uint16_t)(b->param1 & 0xFFFFu);
        }
    } else if (kbl_ci_eq(n, "mo") || kbl_ci_eq(n, "to") || kbl_ci_eq(n, "tog") ||
               kbl_ci_eq(n, "sl") || kbl_ci_has(n, "layer")) {
        kind = 2u;
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (kbl_ci_eq(n, "bt") || kbl_ci_has(n, "bluetooth")) {
        kind = 3u;
        mods = (uint8_t)(b->param1 & 0xFFu);
        usage = (uint16_t)(b->param2 & 0xFFFFu);
    } else if (kbl_ci_eq(n, "trans") || kbl_ci_has(n, "transparent")) {
        kind = 4u;
    } else if (kbl_ci_eq(n, "none")) {
        kind = 5u;
    } else if (kbl_ci_has(n, "rgb") || kbl_ci_eq(n, "bl")) {
        kind = 6u;
    } else if (kbl_ci_has(n, "mkp") || kbl_ci_has(n, "mmv") || kbl_ci_has(n, "msc") || kbl_ci_has(n, "mouse")) {
        kind = 7u;
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (kbl_ci_has(n, "soft_off") || kbl_ci_has(n, "reset") || kbl_ci_has(n, "boot")) {
        kind = 8u;
    } else if (kbl_ci_has(n, "tap_dance") || kbl_ci_has(n, "tapdance") || kbl_ci_has(n, "rtd")) {
        kind = 10u;
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (kbl_ci_has(n, "macro") || kbl_ci_has(n, "rmac")) {
        kind = 11u;
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    }
    dst[0] = kind;
    dst[1] = mods;
    sys_put_le16(usage, dst + 2);
}
static uint16_t usage_mask[2],usage_day;
static uint32_t usage_source;

static bool get_piece(uint8_t *p,uint8_t *dst,uint32_t session){
    extern bool velvet_usage_live(uint32_t);
    /* Only one outstanding request. A distinct tag prevents a late theme ACK
     * or a retransmitted fragment from satisfying the next read. */
    sys_put_le32((++nonce<<9)|(p[4]<<8)|0xa7,p+5);
    for(unsigned retry=0;retry<3;retry++){
        if(!velvet_usage_live(session))return false;
        int64_t deadline=k_uptime_get()+3500;
        while(!velvet_web_idle(200)){
            if(k_uptime_get()>deadline||!velvet_usage_live(session))return false;
            k_sleep(K_MSEC(60));
        }
        velvet_web_touch();
        k_spinlock_key_t key=k_spin_lock(&reply_lock);
        k_sem_reset(&reply_ready);memcpy(expected,p,VT_HEADER);waiting=true;
        k_spin_unlock(&reply_lock,key);
        int rc;
#if !IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)
        if(p[4]==1)rc=velvet_web_submit(p,US_REQ);
        else
#endif
        {
            struct zmk_split_relay_event_payload ev={.header.event_type_size=sizeof(VT_EVENT)-1,
                                                     .header.event_data_size=US_REQ};
            strcpy(ev.event_type,VT_EVENT);memcpy(ev.event_data,p,US_REQ);
            rc=zmk_split_central_send_relay_event(&ev);
        }
        bool ok=!rc&&!k_sem_take(&reply_ready,K_MSEC(1050));
        key=k_spin_lock(&reply_lock);waiting=false;
        if(ok)memcpy(dst,answer+4,US_BODY);
        k_spin_unlock(&reply_lock,key);
        if(ok)return true;
        k_sleep(K_MSEC(30));
    }
    return false;
}
static unsigned gather(const uint8_t *req,uint8_t *out,uint32_t session){
    unsigned index=sys_get_le16(req+1);
    uint16_t day=sys_get_le16(req+3);
    uint8_t p[US_REQ]={'V','T',1,US_OP};
    memcpy(p+15,req+3,6);
    if(index==65534){
        if(!usage_source)return 0;
        sys_put_le16(0,out+8);
        for(unsigned i=0;i<61;i++)velvet_encode_binding(i,out+12+4*i);
        sys_put_le32(usage_source,out+4);sys_put_le16(61,out+10);
        return 256;
    }
    if(index==65535){
        usage_epoch=0;
        usage_cookie=sys_rand32_get()|1u;
        sys_put_le32(usage_cookie,p+11);
        p[9]=US_META;
        uint8_t meta[36];
        uint16_t estimated=0;
        for(unsigned side=0;side<2;side++){
            p[4]=side;
            for(p[10]=0;p[10]<3;p[10]++)
                if(!get_piece(p,meta+p[10]*US_BODY,session))return 0;
            memcpy(out+12+12*side,meta,12);
            memcpy(out+36+8*side,meta+12,8);
            if(!side)usage_source=sys_get_le32(meta+20)|1u;
            usage_mask[side]=sys_get_le16(meta+24);
            estimated|=sys_get_le16(meta+26);
        }
        out[15]=(uint8_t)estimated; /* Low byte here, high in second reserved byte. */
        out[27]=estimated>>8;
#if IS_ENABLED(CONFIG_SHIELD_VELVET_NANO_DONGLE)
        memcpy(out+52,VELVET_BUILD_ID,8);
#endif
        unsigned n=0;
        for(unsigned i=0;i<US_DAYS;i++)if((usage_mask[0]|usage_mask[1])&(1u<<i))n++;
        sys_put_le16(n,out+8);usage_day=day;usage_epoch=session;
    }else{
        if(usage_epoch!=session||day!=usage_day)return 0;
        sys_put_le32(usage_cookie,p+11);
        int offset=us_index(usage_mask[0]|usage_mask[1],index);
        if(offset<0)return 0;
        p[9]=offset;
        sys_put_le16(day-offset,out+8);
        for(unsigned side=0;side<2;side++){
            if(!(usage_mask[side]&(1u<<offset)))continue;
            uint8_t row[US_PIECES*US_BODY];
            p[4]=side;
            for(p[10]=0;p[10]<US_PIECES;p[10]++)
                if(!get_piece(p,row+US_BODY*p[10],session))return 0;
            for(unsigned i=0;i<61;i++){
                int k=us_key(i,side);if(k>=0)memcpy(out+12+4*i,row+4*k,4);
            }
        }
    }
    sys_put_le32(usage_source,out+4);sys_put_le16(61,out+10);
    return index==65535?60:256;
}
unsigned velvet_usage_call(const uint8_t *req,uint8_t *out,uint32_t session){
    memcpy(out,req,3);out[3]=2;
    if(k_mutex_lock(&transfer_lock,K_NO_WAIT))return 12;
    unsigned size=gather(req,out,session);
    k_mutex_unlock(&transfer_lock);
    if(size)out[3]=0;
    return size?size:12;
}
