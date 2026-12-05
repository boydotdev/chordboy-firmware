/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define __attribute__(x)
static uint8_t nor[0x100000], before[8192];
static int fail_bytes=-1, readonly;
static int st_read(uint32_t off,void *p,uint32_t n) { memcpy(p,nor+off,n);return 0; }
static int st_erase(uint32_t off) { if(!readonly) memset(nor+off,255,4096);return 0; }
static int st_prog(uint32_t off,const void *p,uint32_t n) {
    const uint8_t *s=p; uint32_t i;
    assert((off&255)+n<=256);
    for(i=0;i<n;i++) { if(fail_bytes==0)return -1;if(fail_bytes>0)fail_bytes--;if(!readonly)nor[off+i]&=s[i]; }
    return 0;
}
#include "../firmware/src/storage.c"
#include "../firmware/chordboy/chord_core.c"
#include "../firmware/chordboy/persistence.c"
int cb_store_read(uint8_t object,void *p,uint32_t n) { return st_load(OBJ_PROJECT0+object,p,n); }
int cb_store_write(uint8_t object,const void *p,uint32_t n) { return st_save(OBJ_PROJECT0+object,p,n); }
static cb_settings_t defaults(void) {
    cb_settings_t s={0}; s.velocity=100;s.midi_in_channel=16;s.midi_out=1;s.motion=1;s.atmosphere=1;
    s.bpm=120;s.hold_ms=400;s.arp=(cb_arp_t){2,0,70,1};s.strum=(cb_strum_t){40,0,0,0};return s;
}
int main(void) {
    cb_bank_t a={0},b={0},out; cb_settings_t s=defaults(),t;
    uint8_t data[CB_SETTINGS_SIZE], encoded[CB_SETTINGS_SIZE]; unsigned i; cb_save_clock_t clock={0};
    memset(nor,255,sizeof nor);out=a;t=s;
    assert(cb_persistence_load_bank(&out)==CB_UNAVAILABLE && !memcmp(&out,&a,sizeof a));
    assert(cb_persistence_load_settings(&t)==CB_UNAVAILABLE && t.bpm==120);
    /* Foreign Felucca records never become ChordBoy memories/settings. */
    memset(data,0,sizeof data);memcpy(data,"FUN0",4);
    assert(st_save(OBJ_PROJECT0,data,147)==0);
    assert(st_save(OBJ_PROJECT0+1,data,360)==0);
    assert(cb_persistence_load_bank(&out)==CB_INVALID && !memcmp(&out,&a,sizeof a));
    assert(cb_persistence_load_settings(&t)==CB_INVALID && t.bpm==120);
    memset(nor+0x97000,255,16384);
    for(i=0;i<27;i++) a.pad[i]=(cb_pad_memory_t){(uint8_t)(i%16),(int8_t)((int)(i%7)-3),(uint8_t)(i%4),(uint8_t)(i%5),(uint8_t)(i%8)};
    assert(cb_persistence_save_bank(&a)==CB_OK);assert(cb_persistence_load_bank(&out)==CB_OK && !memcmp(&a,&out,sizeof a));
    b=a;b.pad[7].modifiers^=1;
    memcpy(before,nor+0x97000,sizeof before);
    /* Cut at EVERY byte of payload+header, then reboot through the real loader. */
    for(i=0;i<CB_BANK_ENCODED_SIZE+32;i++) {
        memcpy(nor+0x97000,before,sizeof before);fail_bytes=(int)i;
        assert(cb_persistence_save_bank(&b)==CB_IO_ERROR);fail_bytes=-1;
        assert(cb_persistence_load_bank(&out)==CB_OK && !memcmp(&out,&a,sizeof a));
    }
    assert(cb_persistence_save_bank(&b)==CB_OK);
    nor[0x98000+256+12]^=1; /* newest B payload corrupt -> valid older A */
    assert(cb_persistence_load_bank(&out)==CB_OK && !memcmp(&a,&out,sizeof a));
    nor[0x97000]^=1;
    assert(cb_persistence_load_bank(&out)==CB_UNAVAILABLE);
    memset(nor+0x97000,255,8192);
    assert(cb_bank_serialize(&a,data,sizeof data)==CB_OK);
    data[8+5*4]=255;cb_put32(data+143,cb_record_crc(data,143));
    assert(cb_store_write(0,data,147)==0);
    assert(cb_persistence_load_bank(&out)==CB_OK);
    for(i=0;i<27;i++) { cb_pad_memory_t fresh={0};assert(!memcmp(&out.pad[i],i==4?&fresh:&a.pad[i],sizeof fresh)); }
    s.sound.engine=3;s.sound.preset=8;s.sound.param_count=128;s.global_count=32;s.mode=CB_MODE_NONE;
    for(i=0;i<128;i++) s.sound.param[i]=(int16_t)((int)i*400-30000);
    for(i=0;i<32;i++) s.global[i]=(int16_t)(i*20);
    assert(cb_persistence_save_settings(&s)==CB_OK);assert(cb_persistence_load_settings(&t)==CB_OK);
    assert(cb_settings_encode(&s,data,sizeof data)==CB_OK);
    assert(cb_settings_encode(&t,encoded,sizeof encoded)==CB_OK && !memcmp(data,encoded,sizeof data));
    { /* CBS1 flags: old zero flags enable Color Splash; only bit 0 is known. */
        cb_settings_t glow=s;
        for(i=0;i<2;i++) {
            glow.atmosphere=(uint8_t)i;
            assert(cb_settings_encode(&glow,data,sizeof data)==CB_OK && data[5]==!i);
            t=s;assert(cb_settings_decode(&t,data,sizeof data)==CB_OK && t.atmosphere==i);
            assert(cb_persistence_save_settings(&glow)==CB_OK);
            assert(cb_persistence_load_settings(&t)==CB_OK && t.atmosphere==i);
        }
        data[5]=0;cb_put32(data+356,cb_record_crc(data,356));
        t=s;t.atmosphere=0;assert(cb_settings_decode(&t,data,sizeof data)==CB_OK && t.atmosphere==1);
        data[5]=2;cb_put32(data+356,cb_record_crc(data,356));
        t=s;assert(cb_settings_decode(&t,data,sizeof data)==CB_INVALID && !memcmp(&s,&t,sizeof s));
        glow.atmosphere=2;assert(cb_settings_encode(&glow,data,sizeof data)==CB_INVALID);
        assert(cb_settings_encode(&s,data,sizeof data)==CB_OK);
    }
    memcpy(before,nor+0x99000,sizeof before);
    for(i=0;i<CB_SETTINGS_SIZE+32;i++) {
        cb_settings_t changed=s, loaded;
        changed.sound.param[7]++;
        memcpy(nor+0x99000,before,sizeof before);fail_bytes=(int)i;
        assert(cb_persistence_save_settings(&changed)==CB_IO_ERROR);fail_bytes=-1;
        assert(cb_persistence_load_settings(&loaded)==CB_OK);
        assert(cb_settings_encode(&loaded,data,sizeof data)==CB_OK && !memcmp(data,encoded,sizeof data));
    }
    assert(cb_settings_encode(&s,data,sizeof data)==CB_OK);data[9]=0;cb_put32(data+356,cb_record_crc(data,356));
    t=s;assert(cb_settings_decode(&t,data,sizeof data)==CB_INVALID && !memcmp(&s,&t,sizeof s));
    data[0]^=1;assert(cb_settings_decode(&t,data,sizeof data)==CB_INVALID);
    { /* MIDI OUT PATCHBOY (2) round-trips in CBS1 v1; 3 is rejected. */
        cb_settings_t pb=s; pb.midi_out=2;
        assert(cb_settings_encode(&pb,data,sizeof data)==CB_OK && data[12]==2);
        t=s;assert(cb_settings_decode(&t,data,sizeof data)==CB_OK && t.midi_out==2);
        data[12]=3;cb_put32(data+356,cb_record_crc(data,356)); /* MATRIX */
        t=s;assert(cb_settings_decode(&t,data,sizeof data)==CB_OK && t.midi_out==3);
        data[12]=4;cb_put32(data+356,cb_record_crc(data,356));
        t=s;assert(cb_settings_decode(&t,data,sizeof data)==CB_INVALID && t.midi_out==s.midi_out);
    }
    { /* CBRT routing: own record; a session decode keeps the caller's matrix. */
        cb_route_t r[CB_ROUTE_COUNT],back[CB_ROUTE_COUNT]; uint8_t w[CB_ROUTE_SIZE];
        for(i=0;i<CB_ROUTE_COUNT;i++) r[i]=(cb_route_t){(uint8_t)(15-i),(uint8_t)(0x81u>>(i%8))};
        assert(cb_route_encode(r,w,sizeof w)==CB_OK && !memcmp(w,"CBRT",4) && w[4]==1 && w[6]==CB_ROUTE_SIZE);
        assert(cb_route_decode(back,w,sizeof w)==CB_OK && !memcmp(r,back,sizeof r));
        assert(cb_route_decode(back,w,sizeof w-1)==CB_INVALID);
        w[10]^=1; assert(cb_route_decode(back,w,sizeof w)==CB_INVALID); w[10]^=1;
        w[8]=16; cb_put32(w+CB_ROUTE_SIZE-4,cb_record_crc(w,CB_ROUTE_SIZE-4));
        assert(cb_route_decode(back,w,sizeof w)==CB_INVALID);
        r[3].channel=16; assert(cb_route_encode(r,w,sizeof w)==CB_INVALID); r[3].channel=1;
        assert(cb_persistence_save_route(r)==CB_OK);
        memset(back,0,sizeof back); assert(cb_persistence_load_route(back)==CB_OK && !memcmp(r,back,sizeof r));
        assert(cb_settings_encode(&s,data,sizeof data)==CB_OK);
        t=s; for(i=0;i<CB_ROUTE_COUNT;i++) t.route[i]=r[i];
        assert(cb_settings_decode(&t,data,sizeof data)==CB_OK && !memcmp(t.route,r,sizeof r));
    }
    readonly=1;assert(cb_persistence_save_bank(&b)==CB_IO_ERROR);readonly=0;
    clock.edit=0;
    assert(!cb_save_due(&clock,0,1,1,0));
    for(i=100;i<1500;i+=100) assert(!cb_save_due(&clock,i,1,1,0));
    assert(cb_save_due(&clock,1500,1,1,0)); /* exact edit boundary */
    assert(!cb_save_due(&clock,1600,0,1,0)); /* selecting only */
    assert(!cb_save_due(&clock,1700,1,0,0));
    for(i=1800;i<2700;i+=100) assert(!cb_save_due(&clock,i,1,1,0));
    assert(cb_save_due(&clock,2700,1,1,0)); /* exact quiet boundary */
    assert(!cb_save_due(&clock,2800,1,1,1)); /* playback/transfer guard */
    clock.wrote=1;clock.write=2800;
    for(i=2900;i<4800;i+=100) assert(!cb_save_due(&clock,i,1,1,0));
    assert(cb_save_due(&clock,4800,1,1,0));
    clock.edit=4901;
    assert(!cb_save_due(&clock,4900,1,1,0)); /* ISR edited after main captured its timestamp */
    assert(!cb_save_due(&clock,10000,1,1,0)); /* missed service resets quiet */
    clock=(cb_save_clock_t){0};clock.edit=0xfffff900u;
    for(i=0;i<=1600;i+=100) {
        uint32_t now=0xfffff900u+i;
        assert(cb_save_due(&clock,now,1,1,0)==(i>=1500));
    }
    /* Calibration is a separate A/B object and is untouched. */
    memset(data,42,32);assert(st_save(OBJ_SETTINGS,data,32)==0);
    assert(cb_persistence_save_bank(&a)==CB_OK);memset(data,0,32);
    assert(st_load(OBJ_SETTINGS,data,32)==32 && data[31]==42);
    puts("ChordBoy persistence: A/B round-trip, every-byte power cuts, fallback/corruption, per-pad recovery, fresh, sound+FX, CBRT routing and timing PASS");return 0;
}
