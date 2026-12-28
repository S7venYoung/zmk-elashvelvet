/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cat_frame.h"
#include "cat_layer.h"
#include "cat_l8.h"

static void check_route(struct cat_status s, const char *mode, const char *output) {
    uint8_t frame[CAT_FRAME_BYTES], expected[CAT_FRAME_BYTES]={0};
    cat_render(frame,s);
    cat_rect(expected,96,27,27,13,true);
    text(expected,98,30,mode,1);
    panel_text_color(expected,141-(int)strlen(output)*3,30,output,1,true);
    for (int y=27;y<40;y++)
        assert(!memcmp(frame+y*20+12,expected+y*20+12,7));
    for (int x=104;x<=144;x+=20)
        assert(!!(frame[43*20+x/8] & (128u>>(x%8)))==s.connected);
}

static void test_routes(void) {
    for (int mode=CAT_NANO;mode<=CAT_SOLO;mode++) {
        const char *label=mode==CAT_NANO?"NANO":"SOLO";
        struct cat_status s={.mode=mode,.connected=true,.output=DASH_OUTPUT_USB};
        check_route(s,label,"USB");
        s.output=DASH_OUTPUT_BLE;
        const char *profiles[]={"--","BLE1","BLE2","BLE3","BLE4","BLE5","--"};
        for (unsigned i=0;i<7;i++) {
            s.profile=i;
            check_route(s,label,profiles[i]);
        }
        s.connected=false;s.profile=2;
        check_route(s,label,"--");
        s.connected=true;s.output=DASH_OUTPUT_NONE;s.profile=0;
        check_route(s,label,"--");
    }
}

int main(int argc,char **argv) {
    test_routes();
    struct { uint8_t before[16],frame[CAT_FRAME_BYTES],after[16]; } b;
    memset(&b,0xa5,sizeof(b));
    for (int connected=0;connected<2;++connected)
        for (unsigned battery=0;battery<=101;++battery)
            for (unsigned layer=0;layer<255;++layer) {
                struct cat_status s={.connected=connected,.battery_valid=battery<=100,
                    .battery=battery,.layer_valid=true,.layer=layer};
                cat_render(b.frame,s);
                for (unsigned i=0;i<16;++i) assert(b.before[i]==0xa5 && b.after[i]==0xa5);
            }
    uint8_t previous[CAT_FRAME_BYTES];
    struct cat_status s={.connected=true,.battery_valid=true,.battery=0,.layer_valid=true};
    cat_render(previous,s);
    s.battery=100;cat_render(b.frame,s);assert(memcmp(previous,b.frame,sizeof(previous)));
    s.battery_valid=false;cat_render(previous,s);assert(memcmp(previous,b.frame,sizeof(previous)));
    struct cat_layer_sample layer={0};
    const uint8_t valid[]={1,31},bad_version[]={2,1},invalid[]={1,255};
    assert(!cat_layer_live(&layer,0));
    assert(!cat_layer_accept(&layer,NULL,2,0));
    assert(!cat_layer_accept(&layer,valid,1,0));
    assert(!cat_layer_accept(&layer,bad_version,2,0));
    assert(!cat_layer_accept(&layer,invalid,2,0));
    assert(cat_layer_accept(&layer,valid,2,0xfffffff0));
    assert(layer.layer==31 && cat_layer_live(&layer,0x10));
    assert(cat_layer_live(&layer,(uint32_t)(0xfffffff0u+4999)));
    assert(!cat_layer_live(&layer,(uint32_t)(0xfffffff0u+5000)));
    struct {uint8_t before[8],pixels[CAT_L8_BYTES],after[8];} expanded;
    memset(&expanded,0xa5,sizeof(expanded));
    for(unsigned tick=0;tick<2000;++tick) {
        s=(struct cat_status){.connected=tick%2,.battery_valid=true,
                              .battery=tick%101,.layer_valid=true,.layer=tick%32};
        cat_render(b.frame,s);
        cat_expand_l8(b.frame,expanded.pixels);
        for(unsigned i=0;i<CAT_L8_BYTES;++i)
            assert(expanded.pixels[i]==((b.frame[i/8]&(128u>>(i%8)))?0:255));
        for(unsigned i=0;i<8;++i)
            assert(expanded.before[i]==0xa5 && expanded.after[i]==0xa5);
    }
    if(argc>1) {
        s=(struct cat_status){.mode=CAT_NANO,.output=DASH_OUTPUT_BLE,.profile=2,
                              .connected=true,.battery_valid=true,.battery=86,
                              .layer_valid=true,.layer=0};
        cat_render(b.frame,s);
        FILE *f=fopen(argv[1],"wb");assert(f);
        fprintf(f,"P4\n160 68\n");assert(fwrite(b.frame,1,sizeof(b.frame),f)==sizeof(b.frame));
        fclose(f);
    }
    puts("Cat display: render boundaries, zero/unknown battery, malformed layer packets and expiry passed");
    return 0;
}
