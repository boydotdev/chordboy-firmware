/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Native real-DSP PCM stream for render_bank_demos.py; never opens MIDI. */
#include <stdio.h>
#include <stdlib.h>
#define main chordboy_host_main
#include "../web/emu/chordboy_web.c"
#undef main
static int render(FILE *out,uint32_t count) {
    while(count) {
        uint32_t i,n=count>4096?4096:count;
        web_render(n);
        for(i=0;i<n;i++) {
            /* Two-channel average at the native 44100 Hz sample rate.
             * No gain normalization hides clipping. */
            float value=(host_l[i]+host_r[i])*16384.f;
            int v=value>32767.f?32767:value< -32768.f?-32768:(int)value;
            uint8_t p[2]={(uint8_t)v,(uint8_t)(v>>8)};
            if(fwrite(p,1,2,out)!=2) return 1;
        }
        count-=n;
    }
    return 0;
}
int main(int argc,char **argv) {
    cb_bank_t bank;uint8_t data[147];unsigned n,k;FILE *out;
    if(argc!=2 || fread(data,1,147,stdin)!=147 || cb_bank_deserialize(&bank,data,147)!=CB_OK) return 2;
    out=fopen(argv[1],"wb");if(!out)return 2;
    web_boot();cb_core_set_bank(&cb_core,&bank);cb_settings.mode=CB_MODE_OFF;
    /* Let default engine initialize before the first attack. */
    web_render(4096);
    for(n=0;n<4096;n++) if(host_l[n]!=0.f || host_r[n]!=0.f) return 3;
    while((k=(unsigned)getchar())!=EOF) {
        if(k>=27) return 2;
        web_keys(1u<<k);if(render(out,48510))return 2; /* 1.1 sec */
        web_keys(0);if(render(out,10290))return 2; /* two beats = 58800 frames */
    }
    if(render(out,44100))return 2;
    for(n=0;n<128;n++) if(cb_local_count[n])return 3;
    return fclose(out)!=0;
}
