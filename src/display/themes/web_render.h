/* SPDX-License-Identifier: MIT */
#pragma once
#include "../common/web_theme.h"
#include "cat/cat_frame.h"

static inline void vt_draw(uint8_t *p, const uint8_t *a, struct cat_status s, unsigned tick) {
    static const int8_t bounce[]={0,-2,0,2};
    bool dark=a[2]&1;
    int dy=(a[2]&2) ? bounce[tick%4] : 0;
    const uint8_t *frame=a+VT_LAYOUT+(tick%a[3])*VT_FRAME;
    memset(p,dark?0xff:0,PANEL_BYTES);
    for (int y=0; y<a[7]; ++y) for (int x=0; x<a[6]; ++x)
        if (frame[y*12+x/8] & (128u>>(x%8))) px(p,a[4]+x,a[5]+y+dy,!dark);
    int x=a[8], y=a[9];
    if (x!=255) {
        char percent[5]="--";
        bool valid=s.battery_valid && s.battery<=100;
        if (valid) cat_number(percent,s.battery,true);
        box(p,x,y,60,14,dark); box(p,x,y+1,27,12,!dark); box(p,x+27,y+4,2,6,!dark);
        box(p,x+2,y+3,23,8,dark);
        if (valid) box(p,x+3,y+4,(21*s.battery+50)/100,6,!dark);
        panel_text_color(p,x+36,y+4,percent,1,!dark);
    }
    x=a[10]; y=a[11];
    if (x!=255) {
        box(p,x,y,34,13,!dark);
        panel_text_color(p,x+6,y+3,s.mode==CAT_NANO?"NANO":"SOLO",1,dark);
    }
    x=a[12]; y=a[13];
    if (x!=255) {
        char layer_name[6]="L-";
        if (s.connected && s.layer_valid && s.layer<32) cat_number(layer_name+1,s.layer+1,false);
        box(p,x,y,23,13,dark); panel_text_color(p,x+3,y+3,layer_name,1,!dark);
    }
    x=a[14]; y=a[15];
    if (x!=255) {
        char ble[]="BLE1";
        const char *out="--";
        box(p,x,y,60,18,dark);
        if (s.connected && dash_output_valid(s.output,s.profile)) {
            if (s.output==DASH_OUTPUT_USB) out="USB";
            if (s.output==DASH_OUTPUT_BLE) {
                ble[3]='0'+s.profile; out=ble;
                for (int i=0;i<3;i++) box(p,x+49+4*i,y+12-4*i,3,4+i*4,!dark);
            }
        }
        panel_text_color(p,x+1,y+2,out,2,!dark);
    }
}
