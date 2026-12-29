/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../common/web_transfer.h"
int main(void) {
    struct vt_activity activity={0};
    assert(vt_idle(&activity,0,2000));
    vt_key(&activity,1,true,UINT32_MAX-10);
    vt_key(&activity,1,true,UINT32_MAX-9); /* repeat press does not overcount */
    assert(!vt_idle(&activity,90000,500)); /* held keys never time out */
    vt_key(&activity,65,true,10); vt_key(&activity,1,false,12);
    assert(!vt_idle(&activity,90000,500));
    vt_key(&activity,65,false,20);
    assert(!vt_idle(&activity,519,500) && vt_idle(&activity,520,500));
    assert(!vt_idle(&activity,2019,2000) && vt_idle(&activity,2020,2000));
    vt_key(&activity,127,true,30); vt_key(&activity,127,false,UINT32_MAX-10);
    assert(!vt_idle(&activity,488,500) && vt_idle(&activity,489,500));
    vt_key(&activity,128,true,40); assert(vt_idle(&activity,500,500));
    uint8_t body[VT_MAX]={1,0,0,4,64,0,96,68,255,0,255,0,255,0,255,0};
    uint8_t p[24]={'V','T',1,VT_BEGIN,0};
    p[9]=VT_MAX&255; p[10]=VT_MAX>>8;
    dash_debug_put32(p+5,velvet_crc32(body,sizeof(body)));
    assert(vt_target(p,11,0) && !vt_target(p,11,1) && !vt_target(p,11,2));
    assert(!vt_target(p,25,0) && !vt_target(p,10,0));
    struct vt_upload u={0};assert(vt_stage(&u,p,11,0)==VT_OK);
    for(unsigned i=0;i<VT_MAX;i+=VT_ESB_CHUNK) {
        unsigned n=VT_MAX-i<VT_ESB_CHUNK?VT_MAX-i:VT_ESB_CHUNK;
        p[3]=VT_DATA; p[9]=i; p[10]=i>>8; memcpy(p+11,body+i,n);
        assert(vt_target(p,11+n,0));
        assert(vt_stage(&u,p,11+n,0)==VT_OK);
        assert(vt_stage(&u,p,11+n,0)==VT_OK); /* lost acknowledgement */
    }
    p[3]=VT_CHECK; p[9]=VT_MAX&255; p[10]=VT_MAX>>8;
    assert(vt_stage(&u,p,11,0)==VT_OK && vt_valid(&u.record,0));
    puts("Held keys, idle windows, uptime wrap, pipe bounds and 12-byte retries passed");
}
