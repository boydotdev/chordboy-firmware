/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "banks.h"
#include "factory_banks.h"
/* Local bounded primitives: no hosted libc needed by this module. */
static void cb_bank_name_copy(char *d,const char *s) {
    unsigned i=0; for(;i<16 && s[i];i++) d[i]=s[i];
    for(;i<17;i++) d[i]=0;
}
static uint8_t cb_bank_name_valid(const char *s) {
    unsigned i; for(i=0;i<17;i++) { if(!s[i]) return 1; if(s[i]<32 || s[i]>126) return 0; } return 0;
}
uint32_t cb_bank_fingerprint(const cb_bank_t *b) {
    uint8_t p[CB_BANK_ENCODED_SIZE];
    if(cb_bank_serialize(b,p,sizeof p)!=CB_OK) return 0;
    return cb_get32(p+sizeof p-4);
}
void cb_library_origin(cb_bank_library_t *l,const cb_bank_t *b,const char *name) {
    cb_bank_name_copy(l->origin.name,name); l->origin.fingerprint=cb_bank_fingerprint(b);
}
uint8_t cb_bank_modified(const cb_bank_library_t *l,const cb_bank_t *b) {
    return l->origin.name[0] && l->origin.fingerprint!=cb_bank_fingerprint(b);
}
cb_result_t cb_library_load(cb_bank_library_t *l,cb_core_t *c,const cb_bank_t *b,const char *name) {
    cb_bank_t previous; cb_result_t r;
    if(!name || !cb_bank_name_valid(name)) return CB_INVALID;
    previous=c->bank; r=cb_core_set_bank(c,b);
    if(r!=CB_OK) return r;
    l->undo=previous; l->undo_origin=l->origin; l->has_undo=1;
    cb_library_origin(l,b,name); c->dirty=1; return CB_OK;
}
cb_result_t cb_library_undo(cb_bank_library_t *l,cb_core_t *c) {
    cb_result_t r; if(!l->has_undo) return CB_UNAVAILABLE;
    r=cb_core_set_bank(c,&l->undo); if(r!=CB_OK) return r;
    l->origin=l->undo_origin; l->has_undo=0; c->dirty=1; return CB_OK;
}
void cb_user_bank_name(uint8_t slot,char *name) {
    cb_bank_name_copy(name,"USER 00"); name[5]=(char)('0'+(slot+1)/10); name[6]=(char)('0'+(slot+1)%10);
}
cb_result_t cb_slot_encode(const cb_bank_slot_t *s,uint8_t *p,uint32_t n) {
    if(!s || !p || n<CB_SLOT_SIZE || s->occupied>1 || !cb_bank_name_valid(s->name) ||
       (s->occupied && !s->name[0])) return CB_INVALID;
    cb_record_zero(p,CB_SLOT_SIZE); cb_record_copy(p,"CBUS",4); p[4]=1;p[5]=s->occupied;cb_put16(p+6,CB_SLOT_SIZE);
    if(s->occupied) cb_bank_name_copy((char *)p+8,s->name);
    if(cb_bank_serialize(&s->bank,p+25,CB_BANK_ENCODED_SIZE)!=CB_OK) return CB_INVALID;
    cb_put32(p+172,cb_record_crc(p,172));return CB_OK;
}
cb_result_t cb_slot_decode(cb_bank_slot_t *out,const uint8_t *p,uint32_t n) {
    cb_bank_slot_t s;
    if(!out || !p || n!=CB_SLOT_SIZE || cb_record_diff(p,"CBUS",4) || p[4]!=1 || p[5]>1 ||
       cb_get16(p+6)!=n || cb_get32(p+172)!=cb_record_crc(p,172) || !cb_bank_name_valid((const char *)p+8) ||
       (p[5] && !p[8]) || (!p[5] && p[8])) return CB_INVALID;
    if(cb_bank_deserialize(&s.bank,p+25,CB_BANK_ENCODED_SIZE)!=CB_OK) return CB_INVALID;
    cb_bank_name_copy(s.name,(const char *)p+8);s.occupied=p[5];*out=s;return CB_OK;
}
cb_result_t cb_slot_read(uint8_t slot,cb_bank_slot_t *out) {
    uint8_t p[CB_SLOT_SIZE]={0}; int n;
    if(slot>=CB_USER_BANK_COUNT || !out) return CB_INVALID;
    *out=(cb_bank_slot_t){.occupied=0}; n=cb_store_read((uint8_t)(CB_STORE_SLOT0+slot),p,sizeof p);
    return n<0?CB_UNAVAILABLE:cb_slot_decode(out,p,(uint32_t)n);
}
cb_result_t cb_slot_write(uint8_t slot,const cb_bank_slot_t *s) {
    uint8_t p[CB_SLOT_SIZE]; if(slot>=CB_USER_BANK_COUNT || cb_slot_encode(s,p,sizeof p)!=CB_OK) return CB_INVALID;
    return cb_store_write((uint8_t)(CB_STORE_SLOT0+slot),p,sizeof p)?CB_IO_ERROR:CB_OK;
}
cb_result_t cb_origin_encode(const cb_bank_origin_t *o,uint8_t *p,uint32_t n) {
    if(!o || !p || n<CB_ORIGIN_SIZE || !cb_bank_name_valid(o->name)) return CB_INVALID;
    cb_record_zero(p,CB_ORIGIN_SIZE);cb_record_copy(p,"CBO1",4);p[4]=1;cb_put16(p+6,CB_ORIGIN_SIZE);
    cb_bank_name_copy((char *)p+8,o->name); cb_put32(p+28,o->fingerprint); cb_put32(p+32,cb_record_crc(p,32));return CB_OK;
}
cb_result_t cb_origin_decode(cb_bank_origin_t *o,const uint8_t *p,uint32_t n) {
    if(!o || !p || n!=CB_ORIGIN_SIZE || cb_record_diff(p,"CBO1",4) || p[4]!=1 || p[5] ||
       cb_get16(p+6)!=n || cb_get32(p+32)!=cb_record_crc(p,32) || !cb_bank_name_valid((const char *)p+8) || p[25] || p[26] || p[27]) return CB_INVALID;
    cb_bank_name_copy(o->name,(const char *)p+8);o->fingerprint=cb_get32(p+28);return CB_OK;
}
cb_result_t cb_origin_read(cb_bank_origin_t *o) {
    uint8_t p[CB_ORIGIN_SIZE]={0};int n=cb_store_read(CB_STORE_ORIGIN,p,sizeof p);
    return n<0?CB_UNAVAILABLE:cb_origin_decode(o,p,(uint32_t)n);
}
cb_result_t cb_origin_write(const cb_bank_origin_t *o) {
    uint8_t p[CB_ORIGIN_SIZE];if(cb_origin_encode(o,p,sizeof p)!=CB_OK) return CB_INVALID;
    return cb_store_write(CB_STORE_ORIGIN,p,sizeof p)?CB_IO_ERROR:CB_OK;
}
uint8_t cb_store_object_valid(uint8_t o) { return o<=CB_STORE_ORIGIN || o==CB_STORE_SEQ || o==CB_STORE_ROUTE || (o>=CB_STORE_SLOT0 && o<CB_STORE_SLOT0+CB_USER_BANK_COUNT); }
uint16_t cb_store_object_size(uint8_t o) {
    return o==CB_STORE_BANK?CB_BANK_ENCODED_SIZE:o==CB_STORE_SESSION?CB_SETTINGS_SIZE:o==CB_STORE_ORIGIN?CB_ORIGIN_SIZE:o==CB_STORE_SEQ?CB_SEQ_STORE_SIZE:o==CB_STORE_ROUTE?CB_ROUTE_SIZE:
        (o==CB_STORE_PATCH0 || o==CB_STORE_PATCH1)?CB_PATCH_BANK_SIZE:
        o>=CB_STORE_SLOT0 && o<CB_STORE_SLOT0+CB_USER_BANK_COUNT?CB_SLOT_SIZE:0;
}
