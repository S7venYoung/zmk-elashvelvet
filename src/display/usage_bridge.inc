/* Included in web_bridge.c to share the serialized split relay and ACK lane. */
#include <zephyr/sys/byteorder.h>
#include <zephyr/random/random.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
static uint32_t usage_cookie,usage_epoch,nonce;

static void velvet_encode_binding(uint32_t pos, uint8_t dst[4]) {
    memset(dst, 0, 4);
    const struct zmk_behavior_binding *b = zmk_keymap_get_layer_binding_at_idx(0, pos);
    if (!b || !b->behavior_dev) return;
    const char *n = b->behavior_dev;
    uint8_t kind = 0, mods = 0;
    uint16_t usage = 0;
    if (!strcmp(n, "KEY_PRESS") || !strcmp(n, "kp")) {
        uint8_t page = (uint8_t)((b->param1 >> 16) & 0xFFu);
        kind = (page == 0x0Cu) ? 9u : 1u;
        mods = (uint8_t)((b->param1 >> 24) & 0xFFu);
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (!strcmp(n, "MOD_TAP") || !strcmp(n, "mt")) {
        kind = 1u;
        mods = (uint8_t)((b->param2 >> 24) & 0xFFu);
        usage = (uint16_t)(b->param2 & 0xFFFFu);
    } else if (!strcmp(n, "LAYER_TAP") || !strcmp(n, "lt")) {
        if (b->param2) {
            kind = 1u;
            mods = (uint8_t)((b->param2 >> 24) & 0xFFu);
            usage = (uint16_t)(b->param2 & 0xFFFFu);
        } else {
            kind = 2u;
            usage = (uint16_t)(b->param1 & 0xFFFFu);
        }
    } else if (!strcmp(n, "MO") || !strcmp(n, "TO") || !strcmp(n, "TOG") || !strcmp(n, "SL") ||
               strstr(n, "LAYER") || strstr(n, "mo") == n) {
        kind = 2u;
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (!strcmp(n, "BT") || !strcmp(n, "BLUETOOTH")) {
        kind = 3u;
        mods = (uint8_t)(b->param1 & 0xFFu);
        usage = (uint16_t)(b->param2 & 0xFFFFu);
    } else if (!strcmp(n, "TRANS") || !strcmp(n, "TRANSPARENT")) {
        kind = 4u;
    } else if (!strcmp(n, "NONE")) {
        kind = 5u;
    } else if (strstr(n, "RGB") || strstr(n, "BL")) {
        kind = 6u;
    } else if (strstr(n, "MKP") || strstr(n, "MMV") || strstr(n, "MSC") || strstr(n, "MOUSE")) {
        kind = 7u;
        usage = (uint16_t)(b->param1 & 0xFFFFu);
    } else if (strstr(n, "SOFT_OFF") || strstr(n, "RESET") || strstr(n, "BOOT")) {
        kind = 8u;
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
