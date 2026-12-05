/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "persistence.h"
static void cb_record_copy(void *to,const void *from,uint32_t n) {
    uint8_t *d=to; const uint8_t *s=from; while(n--) *d++=*s++;
}
static void cb_record_zero(void *to,uint32_t n) { uint8_t *d=to; while(n--) *d++=0; }
static int cb_record_diff(const void *a,const void *b,uint32_t n) {
    const uint8_t *x=a,*y=b; while(n--) if(*x++!=*y++) return 1; return 0;
}
static void cb_put16(uint8_t *p, uint16_t n) { p[0]=(uint8_t)n; p[1]=(uint8_t)(n>>8); }
static uint16_t cb_get16(const uint8_t *p) { return (uint16_t)(p[0]+((uint16_t)p[1]<<8)); }
static void cb_put32(uint8_t *p, uint32_t n) { unsigned i; for(i=0;i<4;i++) p[i]=(uint8_t)(n>>(i*8)); }
static uint32_t cb_get32(const uint8_t *p) { return (uint32_t)cb_get16(p)|((uint32_t)cb_get16(p+2)<<16); }
static uint32_t cb_record_crc(const uint8_t *p, uint32_t n)
{
    uint32_t c=0xffffffffu, i; unsigned b;
    for(i=0;i<n;i++) { c^=p[i]; for(b=0;b<8;b++) c=(c>>1)^((c&1)?0xedb88320u:0); }
    return ~c;
}
static int cb_settings_valid(const cb_settings_t *s)
{
    return s && s->bare_key<=1 && s->velocity>=1 && s->velocity<=127 &&
        s->midi_channel<=15 && s->midi_in_channel<=16 && s->midi_out<=3 &&
        s->clock_source<=2 && s->motion<=1 && s->atmosphere<=1 && s->usb_audio_rate<=1 &&
        s->bpm>=40 && s->bpm<=240 && s->hold_ms>=250 && s->hold_ms<=2000 &&
        (unsigned)s->mode<=CB_MODE_NONE && s->arp.rate<=7 && s->arp.pattern<=5 &&
        s->arp.gate_percent>=1 && s->arp.gate_percent<=200 && s->arp.octaves>=1 && s->arp.octaves<=3 &&
        s->strum.interval_ms>=1 && s->strum.interval_ms<=1000 && s->strum.direction<=2 &&
        s->strum.human_percent<=100 && s->strum.let_ring<=1 &&
        s->sound.param_count<=CB_SOUND_PARAM_CAP && s->global_count<=CB_GLOBAL_PARAM_CAP;
}
/* CBS1 v1: magic, version, flags (bit 0: Color Splash OFF; others invalid),
 * LE16 size 360, settings/sound/global payload, LE32 CRC32 at byte 356. */
cb_result_t cb_settings_encode(const cb_settings_t *s, uint8_t *p, uint32_t n)
{
    unsigned i;
    if(!p || n<CB_SETTINGS_SIZE || !cb_settings_valid(s)) return CB_INVALID;
#ifdef CB_SETTINGS_VALIDATE
    if(CB_SETTINGS_VALIDATE(s)!=CB_OK) return CB_INVALID;
#endif
    cb_record_zero(p,CB_SETTINGS_SIZE); cb_record_copy(p,"CBS1",4); p[4]=1; p[5]=(uint8_t)!s->atmosphere;
    cb_put16(p+6,CB_SETTINGS_SIZE);
    p[8]=s->bare_key; p[9]=s->velocity; p[10]=s->midi_channel; p[11]=s->midi_in_channel;
    p[12]=s->midi_out; p[13]=s->clock_source; p[14]=s->motion; p[15]=s->usb_audio_rate;
    cb_put16(p+16,s->bpm); cb_put16(p+18,s->hold_ms); p[20]=(uint8_t)s->mode;
    p[21]=s->arp.rate; p[22]=s->arp.pattern; p[23]=s->arp.gate_percent; p[24]=s->arp.octaves;
    cb_put16(p+25,s->strum.interval_ms); p[27]=s->strum.direction; p[28]=s->strum.human_percent; p[29]=s->strum.let_ring;
    p[30]=s->sound.engine; p[31]=s->sound.preset; cb_put16(p+32,s->sound.param_count); cb_put16(p+34,s->global_count);
    for(i=0;i<s->sound.param_count;i++) cb_put16(p+36+2*i,(uint16_t)s->sound.param[i]);
    /* Optional FX origin fits in the 34 reserved bytes after 111 parameters.
     * Older CBS1 readers ignore it. Never overlap a larger parameter array. */
    if(s->sound.fx_origin_valid && s->sound.param_count<=111) {
        p[258]='F'; p[259]='X'; p[260]=s->sound.user_slot;
        for(i=0;i<9;i++) cb_put16(p+261+2*i,(uint16_t)s->sound.fx_original[i]);
        cb_record_copy(p+279,s->sound.source_name,12);
    }
    for(i=0;i<s->global_count;i++) cb_put16(p+292+2*i,(uint16_t)s->global[i]);
    cb_put32(p+CB_SETTINGS_SIZE-4,cb_record_crc(p,CB_SETTINGS_SIZE-4)); return CB_OK;
}
cb_result_t cb_settings_decode(cb_settings_t *out, const uint8_t *p, uint32_t n)
{
    cb_settings_t s; unsigned i;
    if(!out || !p || n!=CB_SETTINGS_SIZE || cb_record_diff(p,"CBS1",4) || p[4]!=1 || (p[5]&~1u) ||
       cb_get16(p+6)!=n || cb_get32(p+n-4)!=cb_record_crc(p,n-4)) return CB_INVALID;
    cb_record_zero(&s,sizeof s);
    s.atmosphere=(uint8_t)!(p[5]&1u);
    s.bare_key=p[8]; s.velocity=p[9]; s.midi_channel=p[10]; s.midi_in_channel=p[11];
    s.midi_out=p[12]; s.clock_source=p[13]; s.motion=p[14]; s.usb_audio_rate=p[15];
    s.bpm=cb_get16(p+16); s.hold_ms=cb_get16(p+18); s.mode=(cb_mode_t)p[20];
    s.arp=(cb_arp_t){p[21],p[22],p[23],p[24]};
    s.strum=(cb_strum_t){cb_get16(p+25),p[27],p[28],p[29]};
    s.sound.engine=p[30]; s.sound.preset=p[31]; s.sound.param_count=cb_get16(p+32); s.global_count=cb_get16(p+34);
    if(!cb_settings_valid(&s)) return CB_INVALID;
    for(i=0;i<s.sound.param_count;i++) { uint16_t v=cb_get16(p+36+2*i); s.sound.param[i]=(int16_t)(v<32768?v:(int32_t)v-65536); }
    if(s.sound.param_count<=111 && p[258]=='F' && p[259]=='X') {
        if(p[260]>32) return CB_INVALID;
        s.sound.fx_origin_valid=1; s.sound.user_slot=p[260];
        for(i=0;i<9;i++) s.sound.fx_original[i]=(int16_t)cb_get16(p+261+2*i);
        for(i=0;i<12;i++) {
            if(p[279+i] && (p[279+i]<32 || p[279+i]>126)) return CB_INVALID;
            s.sound.source_name[i]=(char)p[279+i];
        }
    }
    for(i=0;i<s.global_count;i++) { uint16_t v=cb_get16(p+292+2*i); s.global[i]=(int16_t)(v<32768?v:(int32_t)v-65536); }
    /* CBS1 carries no routing: a session load keeps the caller's (CBRT-owned) matrix. */
    for(i=0;i<CB_ROUTE_COUNT;i++) s.route[i]=out->route[i];
#ifdef CB_SETTINGS_VALIDATE
    if(CB_SETTINGS_VALIDATE(&s)!=CB_OK) return CB_INVALID;
#endif
    *out=s; return CB_OK;
}
/* CBRT v1: "CBRT", version 1, 0, LE16 size 28, 8 x (channel 0..15, voice mask), LE32 CRC32. */
cb_result_t cb_route_encode(const cb_route_t *r, uint8_t *p, uint32_t n)
{
    unsigned i;
    if(!r || !p || n<CB_ROUTE_SIZE) return CB_INVALID;
    for(i=0;i<CB_ROUTE_COUNT;i++) if(r[i].channel>15) return CB_INVALID;
    cb_record_zero(p,CB_ROUTE_SIZE); cb_record_copy(p,"CBRT",4); p[4]=1; cb_put16(p+6,CB_ROUTE_SIZE);
    for(i=0;i<CB_ROUTE_COUNT;i++) { p[8+2*i]=r[i].channel; p[9+2*i]=r[i].voices; }
    cb_put32(p+CB_ROUTE_SIZE-4,cb_record_crc(p,CB_ROUTE_SIZE-4)); return CB_OK;
}
cb_result_t cb_route_decode(cb_route_t *out, const uint8_t *p, uint32_t n)
{
    unsigned i;
    if(!out || !p || n!=CB_ROUTE_SIZE || cb_record_diff(p,"CBRT",4) || p[4]!=1 || p[5] ||
       cb_get16(p+6)!=n || cb_get32(p+n-4)!=cb_record_crc(p,n-4)) return CB_INVALID;
    for(i=0;i<CB_ROUTE_COUNT;i++) if(p[8+2*i]>15) return CB_INVALID;
    for(i=0;i<CB_ROUTE_COUNT;i++) { out[i].channel=p[8+2*i]; out[i].voices=p[9+2*i]; }
    return CB_OK;
}
cb_result_t cb_persistence_load_route(cb_route_t *r)
{
    uint8_t p[CB_ROUTE_SIZE]={0}; int n=cb_store_read(CB_STORE_ROUTE,p,sizeof p);
    return n<0?CB_UNAVAILABLE:cb_route_decode(r,p,(uint32_t)n);
}
cb_result_t cb_persistence_save_route(const cb_route_t *r)
{
    uint8_t p[CB_ROUTE_SIZE];
    if(cb_route_encode(r,p,sizeof p)!=CB_OK) return CB_INVALID;
    return cb_store_write(CB_STORE_ROUTE,p,sizeof p)==0?CB_OK:CB_IO_ERROR;
}
cb_result_t cb_persistence_load_bank(cb_bank_t *b)
{
    uint8_t p[CB_BANK_ENCODED_SIZE]={0}; unsigned i; cb_bank_t tmp;
    int n;
    if(!b) return CB_INVALID;
    n=cb_store_read(CB_STORE_BANK,p,sizeof p);
    if(n<0) return CB_UNAVAILABLE;
    /* Strict record integrity, independent semantic recovery for each pad. */
    if(n!=sizeof p || cb_record_diff(p,"CBKB",4) || p[4]!=1 || p[5] || cb_get16(p+6)!=sizeof p ||
       cb_get32(p+sizeof p-4)!=cb_record_crc(p,sizeof p-4)) return CB_INVALID;
    for(i=0;i<CB_PAD_COUNT;i++) {
        const uint8_t *q=p+8+5*i; int oct=q[1]<128?q[1]:(int)q[1]-256;
        tmp.pad[i]=(cb_pad_memory_t){q[0],(int8_t)oct,q[2],q[3],q[4]};
        if(cb_pad_validate(&tmp.pad[i])!=CB_OK) tmp.pad[i]=(cb_pad_memory_t){0};
    }
    *b=tmp; return CB_OK;
}
cb_result_t cb_persistence_save_bank(const cb_bank_t *b)
{
    uint8_t p[CB_BANK_ENCODED_SIZE];
    if(cb_bank_serialize(b,p,sizeof p)!=CB_OK) return CB_INVALID;
    return cb_store_write(CB_STORE_BANK,p,sizeof p)==0?CB_OK:CB_IO_ERROR;
}
cb_result_t cb_persistence_load_settings(cb_settings_t *s)
{
    uint8_t p[CB_SETTINGS_SIZE]={0}; int n=cb_store_read(CB_STORE_SESSION,p,sizeof p);
    return n<0?CB_UNAVAILABLE:cb_settings_decode(s,p,(uint32_t)n);
}
cb_result_t cb_persistence_save_settings(const cb_settings_t *s)
{
    uint8_t p[CB_SETTINGS_SIZE];
    if(cb_settings_encode(s,p,sizeof p)!=CB_OK) return CB_INVALID;
    return cb_store_write(CB_STORE_SESSION,p,sizeof p)==0?CB_OK:CB_IO_ERROR;
}
uint8_t cb_save_due(cb_save_clock_t *c, uint32_t now, uint8_t dirty, uint8_t quiet, uint8_t guard)
{
    if(!c->started || now-c->service>250u) { c->audio=now; c->started=1; }
    c->service=now;
    if(!quiet) c->audio=now;
    return dirty && quiet && !guard && now-c->edit<0x80000000u &&
        now-c->edit>=1500u && now-c->audio>=1000u &&
        (!c->wrote || now-c->write>=2000u);
}
void cb_persistence_service(uint32_t ms, uint8_t quiet) { (void)ms; (void)quiet; }
