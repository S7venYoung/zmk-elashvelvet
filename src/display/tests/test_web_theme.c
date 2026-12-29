/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../themes/web_render.h"

static struct vt_upload u;
static uint8_t p[VT_HEADER+VT_CHUNK]={'V','T',1};
static int send_packet(unsigned command,unsigned pos,unsigned len) {
    p[3]=command; p[9]=pos; p[10]=pos>>8;
    return vt_stage(&u,p,VT_HEADER+len,0);
}
int main(void) {
    uint8_t body[VT_MAX]={1,0,2,4,64,0,96,68,255,0,255,0,255,0,255,0};
    body[VT_LAYOUT]=128;
    dash_debug_put32(p+5,velvet_crc32(body,sizeof(body)));
    assert(send_packet(VT_INFO,0,0)==VT_OK);
    assert(send_packet(VT_BEGIN,VT_MAX+1,0)==VT_INVALID);
    assert(send_packet(VT_BEGIN,VT_MAX,0)==VT_OK);
    assert(send_packet(VT_DATA,1,1)==VT_SEQUENCE);
    assert(send_packet(VT_COMMIT,VT_MAX,0)==VT_SEQUENCE);
    for(unsigned i=0;i<VT_MAX;i+=VT_CHUNK) {
        unsigned n=VT_MAX-i<VT_CHUNK?VT_MAX-i:VT_CHUNK;
        memcpy(p+VT_HEADER,body+i,n);
        assert(send_packet(VT_DATA,i,n)==VT_OK);
        assert(send_packet(VT_DATA,i,n)==VT_OK);
        p[VT_HEADER]^=1;
        assert(send_packet(VT_DATA,i,n)==VT_SEQUENCE);
    }
    assert(send_packet(VT_CHECK,VT_MAX,0)==VT_OK);
    assert(send_packet(VT_COMMIT,VT_MAX,0)==VT_OK);
    struct vt_record a=u.record, b=a;
    a.generation=UINT32_MAX; b.generation=0;
    assert(vt_latest(&a,&b,0)==&b && !vt_latest(&a,&b,1));
    b.magic=UINT32_MAX; assert(vt_latest(&a,&b,0)==&a);
    b.magic=VT_MAGIC; b.data[16]^=1;assert(vt_latest(&a,&b,0)==&a);
    u.record.data[16]^=1;assert(send_packet(VT_COMMIT,VT_MAX,0)==VT_CORRUPT);
    uint8_t frame[PANEL_BYTES]={0},blank[PANEL_BYTES]={0};
    vt_draw(frame,body,(struct cat_status){0},0);assert(memcmp(frame,blank,sizeof(frame)));
    vt_draw(frame,body,(struct cat_status){0},1);assert(!memcmp(frame,blank,sizeof(frame)));
    body[8]=101;assert(!vt_layout(body,VT_MAX,0));
    body[8]=100;body[4]=65;assert(!vt_layout(body,VT_MAX,0));
    body[4]=64;body[3]=0;assert(!vt_layout(body,VT_MAX,0));
    puts("Web theme staging, validation, recovery and rendering passed");
}
