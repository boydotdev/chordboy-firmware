/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/chordboy/banks.h"
#define __attribute__(x)
#define FELUCCA_APP_STORAGE_COUNT CB_STORAGE_COUNT
#define FELUCCA_APP_STORAGE_SECTOR(obj,copy) if((obj)>=CB_SLOT_ST_BASE) return CB_SLOT_SECTOR(obj,copy)
static uint8_t nor[0x100000], before[8192], protected[0x100000];
static int fail_bytes=-1,readonly;
static int st_read(uint32_t off,void *p,uint32_t n) { assert(off+n<=sizeof nor);memcpy(p,nor+off,n);return 0; }
static void allowed(uint32_t off) { assert((off>=0xA0000 && off<0xC0000) || (off>=0x9B000 && off<0x9D000)); }
static int st_erase(uint32_t off) { allowed(off);if(!readonly)memset(nor+off,255,4096);return 0; }
static int st_prog(uint32_t off,const void *p,uint32_t n) {
    const uint8_t *s=p;uint32_t i;allowed(off);assert((off&255)+n<=256);
    for(i=0;i<n;i++) { if(!fail_bytes)return -1;if(fail_bytes>0)fail_bytes--;if(!readonly)nor[off+i]&=s[i]; }return 0;
}
#include "../firmware/src/storage.c"
#include "../firmware/chordboy/chord_core.c"
#include "../firmware/chordboy/persistence.c"
#include "../firmware/chordboy/banks.c"
static uint32_t object(uint8_t o) { assert(cb_store_object_valid(o));return o>=16?CB_SLOT_ST_BASE+o-16u:o==CB_STORE_ORIGIN?OBJ_PROJECT0+2u:OBJ_PROJECT0+(uint32_t)o; }
int cb_store_read(uint8_t o,void *p,uint32_t n) { return st_load(object(o),p,n); }
int cb_store_write(uint8_t o,const void *p,uint32_t n) { return st_save(object(o),p,n); }
int main(void) {
    cb_bank_slot_t a={0},b,out;unsigned slot,cut,i;cb_bank_origin_t origin={{0},0},read_origin;
    uint8_t raw[CB_SLOT_SIZE];
    memset(nor,255,sizeof nor);memset(nor+0xDC000,0x5a,16384);memset(nor+0xFC000,0xa5,8192);memcpy(protected,nor,sizeof nor);
    assert(CB_SLOT_SECTOR(10,0)==0xA0000 && CB_SLOT_SECTOR(25,1)==0xBF000);
    a.occupied=1;assert(cb_bank_deserialize(&a.bank,cb_factory_payload[0],147)==CB_OK);
    for(slot=0;slot<16;slot++) {
        cb_user_bank_name((uint8_t)slot,a.name);assert(cb_slot_write((uint8_t)slot,&a)==CB_OK);
    }
    for(slot=0;slot<16;slot++) {
        uint32_t base=CB_SLOT_SECTOR(CB_SLOT_ST_BASE+slot,0);
        cb_user_bank_name((uint8_t)slot,a.name);b=a;b.bank.pad[7].inversion=(uint8_t)((b.bank.pad[7].inversion+1)%4);
        memcpy(before,nor+base,sizeof before);
        for(cut=0;cut<CB_SLOT_SIZE+32;cut++) {
            memcpy(nor+base,before,sizeof before);fail_bytes=(int)cut;
            assert(cb_slot_write((uint8_t)slot,&b)==CB_IO_ERROR);fail_bytes=-1;
            assert(cb_slot_read((uint8_t)slot,&out)==CB_OK && !memcmp(&out.bank,&a.bank,sizeof a.bank));
        }
        assert(cb_slot_write((uint8_t)slot,&b)==CB_OK);
        nor[base+4096+256+50]^=1; /* corrupt new B; A survives */
        assert(cb_slot_read((uint8_t)slot,&out)==CB_OK && !memcmp(&out.bank,&a.bank,sizeof a.bank));
        nor[base]^=1;assert(cb_slot_read((uint8_t)slot,&out)==CB_UNAVAILABLE && !out.occupied);
        /* Bad inner schema even with a valid Felucca commit is empty. */
        assert(cb_slot_encode(&a,raw,sizeof raw)==CB_OK);raw[4]=99;
        assert(st_save(CB_SLOT_ST_BASE+slot,raw,sizeof raw)==0);
        assert(cb_slot_read((uint8_t)slot,&out)==CB_INVALID && !out.occupied);
        for(i=0;i<16;i++) if(i!=slot) assert(cb_slot_read((uint8_t)i,&out)==CB_OK && out.occupied);
        assert(cb_slot_write((uint8_t)slot,&a)==CB_OK);
        /* Clearing is an A/B tombstone, never erasing both copies. */
        b=(cb_bank_slot_t){0};assert(cb_slot_write((uint8_t)slot,&b)==CB_OK);
        assert(cb_slot_read((uint8_t)slot,&out)==CB_OK && !out.occupied);
        assert(cb_slot_write((uint8_t)slot,&a)==CB_OK);
    }
    readonly=1;assert(cb_slot_write(0,&a)==CB_IO_ERROR);readonly=0;
    cb_bank_name_copy(origin.name,"AUTUMN LEAVES");origin.fingerprint=cb_bank_fingerprint(&a.bank);
    assert(cb_origin_write(&origin)==CB_OK && cb_origin_read(&read_origin)==CB_OK);
    assert(!strcmp(origin.name,read_origin.name) && origin.fingerprint==read_origin.fingerprint);
    for(i=0;i<sizeof nor;i++) if(!((i>=0xA0000 && i<0xC0000)||(i>=0x9B000 && i<0x9D000))) assert(nor[i]==protected[i]);
    puts("ChordBoy bank NOR: 3,328 byte-cut commits, 16 isolated A/B pairs, inner/outer corruption, tombstones, read-only failure, protected regions PASS");
    return 0;
}
