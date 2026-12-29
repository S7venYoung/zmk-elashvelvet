/* SPDX-License-Identifier: MIT */
#pragma once
#include "../cat/cat_frame.h"
#include "art.h"

/* Each checked-in frame decodes directly into the shared 1-bit panel buffer. */
static inline void collection_unpack(uint8_t *p, const uint8_t *src) {
    for (unsigned i = 0; i < PANEL_BYTES;) {
        unsigned tag = *src++;
        unsigned n = tag < 128 ? tag + 1 : tag - 128 + 3;
        if (n > PANEL_BYTES - i) return;
        if (tag < 128) {
            memcpy(p + i, src, n);
            src += n;
        } else {
            memset(p + i, *src++, n);
        }
        i += n;
    }
}

static inline void collection_battery(uint8_t *p, int x, int y, int w, int h, int b, bool ink) {
    box(p,x,y,w,h,ink);
    box(p,x+1,y+1,w-2,h-2,!ink);
    box(p,x+w,y+2,2,h-4,ink);
    int fill = ((w-4)*b+50)/100;
    if (b) box(p,x+2,y+2,fill ? fill : 1,h-4,ink);
}

static inline void collection_signal(uint8_t *p, int x, int y, bool online) {
    for (int i = 0; i < 4; ++i) {
        int rise = online ? 2*i : 0;
        box(p,x+4*i,y+6-rise,3,2+rise,true);
    }
    if (!online) for (int i = 0; i < 5; ++i) {
        px(p,x+5+i,y-1+i,true);
        px(p,x+9-i,y-1+i,true);
    }
}

static inline void gauge_digit(uint8_t *p, int x, int y, unsigned digit, int z) {
    for (int j = 0; j < 7; ++j)
        for (int i = 0; i < 5; ++i)
            if (gauge_digits[digit*7+j] & (16u >> i)) box(p,x+z*i,y+z*j,z,z,false);
}

static inline void collection_render(uint8_t *p, struct cat_status s, unsigned id, unsigned tick) {
#if defined(CONFIG_SHIELD_VELVET_LEFT)
    const bool right = false;
#else
    const bool right = true;
#endif
    const char *mode = s.mode == CAT_NANO ? "NANO" : "SOLO";
    char ble[] = "BLE1", layer_text[6] = "L-", percent[5] = "--";
    const char *dest = "--";
    if (s.connected && dash_output_valid(s.output, s.profile)) {
        if (s.output == DASH_OUTPUT_USB) dest = "USB";
        if (s.output == DASH_OUTPUT_BLE) {
            ble[3] = '0' + s.profile;
            dest = ble;
        }
    }
    bool online = dest[0] != '-';
    bool valid = s.battery_valid && s.battery <= 100;
    unsigned b = valid ? s.battery : 0;
    if (valid) cat_number(percent,b,true);
    if (s.connected && s.layer_valid && s.layer < 32) cat_number(layer_text+1,s.layer+1,false);
    int lw = 6*(int)strlen(layer_text)-1, bw = 6*(int)strlen(percent)-1;
    int dw = 6*(int)strlen(dest)-1;
    unsigned f = tick % 8;
    int x = right ? 5 : 100;
    switch (id) {
    case 2: { /* Key Cats */
        collection_unpack(p,kitty_frames[f]);
        int z = b < 100 ? 2 : 1;
        collection_battery(p,x,8,b < 100 ? 18 : 25,12,b,true);
        panel_text_color(p,x+56-z*bw,b < 100 ? 7 : 11,percent,z,true);
        panel_text_color(p,x+4,30,mode,1,false);
        panel_text_color(p,x+42-dw/2,30,dest,1,false);
        collection_signal(p,x+2,51,online);
        panel_text_color(p,x+55-2*lw,47,layer_text,2,true);
        break;
    }
    case 3: /* Orbit */
        collection_unpack(p,orbit_frames[0]);
        panel_text_color(p,x+6,9,mode,1,false);
        panel_text_color(p,x+51-lw,9,layer_text,1,false);
        panel_text_color(p,x+27-dw,27,dest,2,false);
        collection_battery(p,x+3,51,19,9,b,false);
        panel_text_color(p,x+51-bw,52,percent,1,false);
        break;
    case 4: { /* Analog. The meter is decorative, driven by the display tick. */
        static const uint8_t levels[] = {2,3,1,4,2,3,5,3,2,4,1,2,4,3,5,2,1};
        x = right ? 4 : 89;
        if (!online) f = 0;
        collection_unpack(p,music_frames[f]);
        panel_text_color(p,x+1,6,mode,1,true);
        panel_text_color(p,x+48-lw,6,layer_text,1,true);
        collection_signal(p,x+51,5,online);
        if (online) {
            for (int i = 0; i <= 6; ++i) {
                box(p,x+1,21+i,1+3*i/2,1,true);
                box(p,x+1,33-i,1+3*i/2,1,true);
            }
        } else box(p,x+1,23,8,8,true);
        panel_text_color(p,x+17,21,dest,2,true);
        for (unsigned j = 0; j < sizeof(levels); ++j) {
            unsigned n = online ? 1+(levels[j]+((f+2*right)%8)*(j%3+1))%5 : 1;
            for (unsigned k = 0; k < n; ++k) box(p,x+1+j*4,48-k*2,3,1,true);
        }
        collection_battery(p,x+1,54,35,9,b,true);
        panel_text_color(p,x+66-bw,55,percent,1,true);
        break;
    }
    case 5: /* Pocket Quest */
        collection_unpack(p,arcade_frames[0]);
        panel_text_color(p,4,4,mode,1,true);
        panel_text_color(p,41,4,dest,1,true);
        panel_text_color(p,82,4,layer_text,1,true);
        collection_battery(p,109,3,18,9,b,true);
        panel_text_color(p,156-bw,4,percent,1,true);
        break;
    case 6: /* Instrument */
        memset(p,0xff,PANEL_BYTES);
        box(p,3,3,88,62,false);
        box(p,4,4,86,60,true);
        panel_text_color(p,8,8,right ? "CELL R" : "CELL L",1,false);
        panel_text_color(p,68,8,"PWR",1,false);
        box(p,8,18,78,1,false);
        gauge_digit(p,9,22,valid ? (b == 100 ? 1 : b/10) : 11,4);
        gauge_digit(p,33,22,valid ? b%10 : 11,4);
        if (b == 100) {
            gauge_digit(p,57,22,0,4);
            panel_text_color(p,80,42,"%",1,false);
        } else if (valid) gauge_digit(p,61,26,10,3);
        for (int i = 0; i < 13; ++i)
            for (int j = 0; j < 7; ++j)
                box(p,8+6*i+(7-j)/3,54+j,i < (13*(int)b+50)/100 ? 4 : 1,1,false);
        box(p,96,3,61,16,false);
        panel_text_color(p,101,8,mode,1,true);
        collection_signal(p,137,7,online);
        panel_text_color(p,126-dw,25,dest,2,false);
        box(p,96,44,61,1,false);
        panel_text_color(p,97,53,"LYR",1,false);
        panel_text_color(p,157-2*lw,50,layer_text,2,false);
        break;
    default:
        cat_render(p,s);
    }
}
