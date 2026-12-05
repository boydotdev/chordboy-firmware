/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "../firmware/chordboy/chord_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "chordboy_goldens.h"

/* An adapter model: preserve owner claims, aggregate physical pitch edges.
 * The production output adapter must do this per destination/channel. */
typedef struct {
    uint8_t claims[CB_PAD_COUNT][128], refs[128];
    unsigned ons, offs, claims_on, claims_off, owner_events[CB_PAD_COUNT];
    uint8_t last_velocity;
} output_t;
static void note_on(void *ctx,cb_owner_t owner,uint8_t note,uint8_t velocity,uint8_t retrigger) {
    output_t *o=ctx;
    assert(owner>=1 && owner<=CB_PAD_COUNT && note<128 && !retrigger);
    assert(!o->claims[owner-1][note]);
    o->claims[owner-1][note]=1; o->claims_on++; o->owner_events[owner-1]++;
    o->last_velocity=velocity;
    if (!o->refs[note]++) o->ons++;
}
static void note_off(void *ctx,cb_owner_t owner,uint8_t note) {
    output_t *o=ctx;
    assert(owner>=1 && owner<=CB_PAD_COUNT && note<128);
    assert(o->claims[owner-1][note] && o->refs[note]);
    o->claims[owner-1][note]=0; o->claims_off++; o->owner_events[owner-1]++;
    if (!--o->refs[note]) o->offs++;
}
static void init(cb_core_t *c,output_t *o) {
    cb_note_sink_t sink={o,note_on,note_off};
    memset(o,0,sizeof(*o)); cb_core_init(c,&sink);
}
static void equal_notes(const cb_notes_t *notes,const uint8_t *expected,unsigned count) {
    assert(notes->count==count && !memcmp(notes->note,expected,count));
}
static int equal_memory(const cb_pad_memory_t *a,const cb_pad_memory_t *b) {
    return a->modifiers==b->modifiers && a->octave==b->octave && a->spread==b->spread &&
        a->inversion==b->inversion && a->voicing==b->voicing;
}
static void equal_bank(const cb_bank_t *a,const cb_bank_t *b) {
    unsigned i;
    for (i=0;i<CB_PAD_COUNT;i++) assert(equal_memory(&a->pad[i],&b->pad[i]));
}
static void table(void) {
    static const uint8_t counts[16]={3,3,4,4,4,4,3,4,4,4,5,5,5,5,5,4};
    static const uint8_t intervals[16][5]={
        {0,4,7},{0,3,7},{0,4,7,10},{0,3,7,10},{0,4,7,11},{0,3,7,11},
        {0,5,7},{0,3,6,10},{0,4,7,14},{0,3,7,14},{0,4,7,10,14},
        {0,3,7,10,14},{0,4,7,11,14},{0,3,7,11,14},{0,5,7,10,14},{0,3,6,9}};
    static const char *const names[16]={"C","Cm","C7","Cm7","Cmaj7","Cm(maj7)","Csus4","Cm7b5",
        "Cadd9","Cm(add9)","C9","Cm9","Cmaj9","Cm(maj9)","C9sus4","Cdim7"};
    cb_notes_t notes; char name[16]; unsigned mask,i;
    for (mask=0;mask<16;mask++) {
        cb_pad_memory_t m={(uint8_t)mask,0,0,0,CB_CLOSE};
        uint8_t expected[5];
        for (i=0;i<counts[mask];i++) expected[i]=60+intervals[mask][i];
        assert(cb_chord_build(60,&m,0,&notes)==CB_OK);
        equal_notes(&notes,expected,counts[mask]);
        assert(cb_chord_name(60,(uint8_t)mask,name,sizeof(name))==CB_OK);
        assert(!strcmp(name,names[mask]));
    }
    assert(cb_chord_name(66,7,name,sizeof(name))==CB_OK && !strcmp(name,"F#m7b5"));
    assert(cb_chord_name(69,14,name,sizeof(name))==CB_OK && !strcmp(name,"A9sus4"));
    assert(cb_chord_name(66,13,name,sizeof(name))==CB_OK && !strcmp(name,"F#m(maj9)"));
    strcpy(name,"unchanged");
    assert(cb_chord_name(66,13,name,9)==CB_INVALID && !strcmp(name,"unchanged"));
    assert(cb_chord_name(128,0,name,sizeof(name))==CB_INVALID);
    assert(cb_chord_name(60,16,name,sizeof(name))==CB_INVALID);
    assert(cb_chord_name(60,0,NULL,10)==CB_INVALID);
}
static void goldens(void) {
    unsigned root,mask,style,spread,inv,i,cases=0;
    cb_notes_t notes;
    for (root=0;root<7;root++) for (mask=0;mask<16;mask++) for (style=0;style<8;style++) {
        /* Task 2453 deliberately corrects the modal minor/sus Quartal stacks.
         * The remaining historical web goldens are still exact. Revised stacks
         * have an independent interval/transform oracle below. */
        if(style==CB_QUARTAL && (mask==1 || mask==3 || mask==5 || mask==7 || mask==9 || mask==11 || mask==13 || mask==14)) continue;
        uint32_t hash=UINT32_C(2166136261);
        for (spread=0;spread<4;spread++) for (inv=0;inv<5;inv++) {
            cb_pad_memory_t m={(uint8_t)mask,0,(uint8_t)spread,(uint8_t)inv,(uint8_t)style};
            assert(cb_chord_build((uint8_t)CB_GOLD_ROOTS[root],&m,0,&notes)==CB_OK);
            hash=(hash^notes.count)*UINT32_C(16777619);
            for (i=0;i<notes.count;i++) hash=(hash^notes.note[i])*UINT32_C(16777619);
            cases++;
        }
        if (hash!=CB_GOLD[root][mask][style]) {
            fprintf(stderr,"golden root=%d mask=%u style=%u got=%08x expected=%08x\n",
                CB_GOLD_ROOTS[root],mask,style,(unsigned)hash,(unsigned)CB_GOLD[root][mask][style]);
            assert(hash==CB_GOLD[root][mask][style]);
        }
    }
    printf("%u web golden voicing cases passed\n",cases);
}
static void modal_quartal(void) {
    unsigned root,mask,spread,inv,i,j;
    const unsigned masks[]={1,3,5,7,9,11,13,14};
    for(root=0;root<128;root++) for(mask=0;mask<8;mask++)
    for(spread=0;spread<4;spread++) for(inv=0;inv<5;inv++) {
        int expected[5]; cb_notes_t out; unsigned used=0;
        cb_pad_memory_t m={(uint8_t)masks[mask],0,(uint8_t)spread,(uint8_t)inv,CB_QUARTAL};
        for(i=0;i<5;i++) {
            int offset=i==4?19:(int)i*5;
            if(m.modifiers==14 && i==3) offset=14;
            expected[i]=(int)root+offset;if(expected[i]>127) expected[i]=127;
        }
        for(i=1;i<5;i+=2) expected[i]+=12*(int)spread;
        for(i=0;i<5;i++) for(j=i+1;j<5;j++) if(expected[j]<expected[i]) { int t=expected[i];expected[i]=expected[j];expected[j]=t; }
        for(i=0;i<inv;i++) expected[i]+=12;
        for(i=0;i<5;i++) for(j=i+1;j<5;j++) if(expected[j]<expected[i]) { int t=expected[i];expected[i]=expected[j];expected[j]=t; }
        for(i=0;i<5;i++) { if(expected[i]>127) expected[i]=127;if(!used || expected[i]!=expected[used-1]) expected[used++]=expected[i]; }
        assert(cb_chord_build((uint8_t)root,&m,0,&out)==CB_OK && out.count==used);
        for(i=0;i<used;i++) assert(out.note[i]==expected[i]);
    }
    puts("Rooted modal Quartal: 20,480 independent register/transform cases passed");
}
static void transforms(void) {
    cb_notes_t n; cb_pad_memory_t m={0,0,1,1,CB_CLOSE};
    const uint8_t expected[]={67,72,76};
    assert(cb_chord_build(60,&m,0,&n)==CB_OK); equal_notes(&n,expected,3);
    m.inversion=4; assert(cb_chord_build(60,&m,0,&n)==CB_OK); equal_notes(&n,expected,3);
    m=(cb_pad_memory_t){0,0,0,0,CB_ROOTLESS_A};
    assert(cb_chord_build(60,&m,0,&n)==CB_OK);
    {const uint8_t ninth[]={64,67,74}; equal_notes(&n,ninth,3);}
    /* Bare Note bypasses ALL styles, spread and inversion, but not octave. */
    for (unsigned style=0;style<CB_VOICING_COUNT;style++) {
        m=(cb_pad_memory_t){0,3,3,4,(uint8_t)style};
        assert(cb_chord_build(60,&m,1,&n)==CB_OK && n.count==1 && n.note[0]==96);
        m.modifiers=1;
        assert(cb_chord_build(60,&m,1,&n)==CB_OK && n.count>1);
    }
    /* Every playable pad/octave/shape is bounded, sorted and unique. */
    for (unsigned pad=0;pad<CB_PAD_COUNT;pad++) for (int oct=-3;oct<=3;oct++)
    for (unsigned mask=0;mask<16;mask++) for (unsigned style=0;style<8;style++)
    for (unsigned spread=0;spread<4;spread++) for (unsigned inv=0;inv<5;inv++) {
        m=(cb_pad_memory_t){(uint8_t)mask,(int8_t)oct,(uint8_t)spread,(uint8_t)inv,(uint8_t)style};
        assert(cb_chord_build((uint8_t)(53+pad),&m,0,&n)==CB_OK);
        assert(n.count && n.count<=CB_MAX_NOTES);
        for (unsigned i=0;i<n.count;i++) {
            assert(n.note[i]<=127);
            if (i) assert(n.note[i]>n.note[i-1]);
        }
    }
}
static void ownership(void) {
    cb_core_t c; output_t o; cb_pad_memory_t m; cb_bank_t bank;
    init(&c,&o);
    assert(cb_core_selected(&c)==7 && !c.held && !c.dirty && !o.ons);
    for (unsigned i=0;i<CB_PAD_COUNT;i++) {
        const cb_pad_memory_t fresh={0}; assert(equal_memory(&c.bank.pad[i],&fresh));
    }
    assert(cb_core_press(&c,7,99)==CB_OK && o.ons==3 && o.last_velocity==99);
    assert(!c.dirty && cb_core_selected(&c)==7);
    assert(cb_core_press(&c,14,88)==CB_OK && o.ons==5 && o.refs[67]==2);
    assert(cb_core_press(&c,14,88)==CB_OK && o.claims_on==6);
    assert(cb_core_selected(&c)==14);
    unsigned other_events=o.owner_events[7];
    assert(cb_core_toggle(&c,14,CB_MOD_MINOR)==CB_OK && c.dirty);
    assert(o.owner_events[7]==other_events && o.refs[67]==2);
    assert(o.offs==1 && o.ons==6); /* only B->Bb for G minor */
    m=c.bank.pad[14]; m.octave=1;
    assert(cb_core_set_pad(&c,14,&m)==CB_OK && o.refs[67]==1);
    assert(o.owner_events[7]==other_events);
    bank=c.bank;
    assert(cb_core_set_bank(&c,&bank)==CB_BUSY);
    cb_core_release(&c,14); /* release by physical pad after transposition */
    assert(cb_core_selected(&c)==7 && o.refs[60] && o.refs[64] && o.refs[67]);
    assert(!c.owned[14].count);
    cb_core_release(&c,7);
    assert(cb_core_selected(&c)==7 && !c.held && o.ons==o.offs);
    unsigned before=o.claims_on+o.claims_off;
    assert(cb_core_toggle(&c,7,CB_MOD_NINTH)==CB_OK);
    assert(o.claims_on+o.claims_off==before); /* silent edit retains focus */
    assert(cb_core_reset_key(&c)==CB_OK && c.bank.pad[7].modifiers==0);
    assert(cb_core_set_bank(&c,&bank)==CB_OK && !c.dirty);
    assert(cb_core_press(&c,7,70)==CB_OK);
    assert(cb_core_press(&c,8,70)==CB_OK);
    assert(cb_core_press(&c,9,70)==CB_OK);
    cb_core_release(&c,8); cb_core_release(&c,9);
    assert(cb_core_selected(&c)==7);
    c.dirty=0;
    assert(cb_core_set_pad(&c,7,&c.bank.pad[7])==CB_OK && !c.dirty);
    assert(cb_core_reset_key(&c)==CB_OK && !c.dirty); /* already fresh */
    assert(cb_core_set_bare(&c,1)==CB_OK && !c.dirty && c.owned[7].count==1);
    assert(cb_core_set_bare(&c,0)==CB_OK && !c.dirty && c.owned[7].count==3);
    assert(cb_core_toggle(&c,7,CB_MOD_MINOR)==CB_OK);
    assert(cb_core_reset_key(&c)==CB_OK && c.owned[7].note[1]==64);
    bank=c.bank;
    uint8_t focus=cb_core_selected(&c),dirty=c.dirty;
    cb_core_panic(&c); cb_core_panic(&c);
    assert(!c.held && cb_core_selected(&c)==focus && c.dirty==dirty && !c.bare_key);
    equal_bank(&c.bank,&bank);
    assert(o.ons==o.offs && o.claims_on==o.claims_off);
    cb_core_release(&c,7);
    /* shared pitch survives whichever owner releases first */
    init(&c,&o);
    assert(cb_core_press(&c,7,90)==CB_OK && cb_core_press(&c,14,90)==CB_OK);
    cb_core_release(&c,7); assert(o.refs[67]==1 && o.offs==2);
    cb_core_release(&c,14); assert(o.offs==5 && o.ons==5);
    /* All 27 owners and sink-less preview use bounded caller storage. */
    init(&c,&o);
    for (unsigned i=0;i<CB_PAD_COUNT;i++) assert(cb_core_press(&c,(uint8_t)i,127)==CB_OK);
    cb_core_panic(&c); assert(!c.held && o.ons==o.offs && cb_core_selected(&c)==26);
    cb_core_init(&c,NULL); assert(cb_core_press(&c,0,1)==CB_OK); cb_core_panic(&c);
}
static uint32_t crc32(const uint8_t *p,size_t n) {
    uint32_t crc=~UINT32_C(0);
    for (size_t i=0;i<n;i++) {
        crc^=p[i];
        for (unsigned j=0;j<8;j++) crc=crc&1 ? (crc>>1)^UINT32_C(0xedb88320):crc>>1;
    }
    return ~crc;
}
static void repair_crc(uint8_t *p) {
    uint32_t crc=crc32(p,CB_BANK_ENCODED_SIZE-4);
    for (unsigned i=0;i<4;i++) p[CB_BANK_ENCODED_SIZE-4+i]=(uint8_t)(crc>>(8*i));
}
static void serialization(void) {
    cb_bank_t bank={0},decoded={0},saved;
    uint8_t data[CB_BANK_ENCODED_SIZE],bad[CB_BANK_ENCODED_SIZE],again[CB_BANK_ENCODED_SIZE];
    for (unsigned i=0;i<CB_PAD_COUNT;i++) bank.pad[i]=(cb_pad_memory_t){i%16,(int8_t)((int)(i%7)-3),i%4,i%5,i%8};
    assert(cb_bank_serialize(&bank,data,sizeof(data))==CB_OK);
    assert(!memcmp(data,"CBKB\1\0\223\0",8) && data[9]==253);
    assert(cb_bank_deserialize(&decoded,data,sizeof(data))==CB_OK);
    equal_bank(&bank,&decoded);
    assert(cb_bank_serialize(&decoded,again,sizeof(again))==CB_OK && !memcmp(data,again,sizeof(data)));
    saved=decoded;
    for (size_t len=0;len<sizeof(data);len++) {
        assert(cb_bank_deserialize(&decoded,data,len)==CB_INVALID); equal_bank(&decoded,&saved);
    }
    assert(cb_bank_deserialize(&decoded,data,sizeof(data)+1)==CB_INVALID);
    /* Every one-bit corruption, including header and CRC, is rejected. */
    for (size_t i=0;i<sizeof(data);i++) for (unsigned bit=0;bit<8;bit++) {
        memcpy(bad,data,sizeof(data)); bad[i]^=1u<<bit;
        assert(cb_bank_deserialize(&decoded,bad,sizeof(bad))==CB_INVALID); equal_bank(&decoded,&saved);
    }
    /* Correct CRC must not bypass version, length or individual field checks. */
    static const uint8_t invalid[5]={16,4,4,5,8};
    for (unsigned pad=0;pad<CB_PAD_COUNT;pad++) for (unsigned field=0;field<5;field++) {
        memcpy(bad,data,sizeof(data)); bad[8+pad*5+field]=invalid[field]; repair_crc(bad);
        assert(cb_bank_deserialize(&decoded,bad,sizeof(bad))==CB_INVALID); equal_bank(&decoded,&saved);
    }
    for (unsigned offset=0;offset<8;offset++) {
        memcpy(bad,data,sizeof(data)); bad[offset]++; repair_crc(bad);
        assert(cb_bank_deserialize(&decoded,bad,sizeof(bad))==CB_INVALID);
    }
    memcpy(bad,data,sizeof(data)); bad[9]=252; repair_crc(bad); /* -4 */
    assert(cb_bank_deserialize(&decoded,bad,sizeof(bad))==CB_INVALID);
    assert(cb_bank_serialize(&bank,data,sizeof(data)-1)==CB_INVALID);
    bank.pad[0].voicing=8;
    assert(cb_bank_validate(&bank)==CB_INVALID && cb_bank_serialize(&bank,data,sizeof(data))==CB_INVALID);
    assert(cb_bank_validate(NULL)==CB_INVALID);
    assert(cb_bank_serialize(NULL,data,sizeof(data))==CB_INVALID);
    assert(cb_bank_deserialize(NULL,data,sizeof(data))==CB_INVALID);
}
/* Exercise repeated ownership transfers and revoices, comparing live claims
 * after each event with the pure preview and the bank's held state. */
static void event_sequences(void) {
    cb_core_t c; output_t o; uint32_t rng=2443;
    init(&c,&o);
    for (unsigned step=0;step<20000;step++) {
        rng=rng*UINT32_C(1664525)+UINT32_C(1013904223);
        uint8_t pad=(uint8_t)((rng>>8)%CB_PAD_COUNT);
        switch (rng%8) {
        case 0: case 1: assert(cb_core_press(&c,pad,100)==CB_OK); break;
        case 2: cb_core_release(&c,pad); break;
        case 3: assert(cb_core_toggle(&c,pad,(uint8_t)(1u<<((rng>>16)%4)))==CB_OK); break;
        case 4: {
            cb_pad_memory_t m={(rng>>4)%16,(int8_t)((int)((rng>>8)%7)-3),
                (rng>>16)%4,(rng>>20)%5,(rng>>24)%8};
            assert(cb_core_set_pad(&c,pad,&m)==CB_OK); break;
        }
        case 5: assert(cb_core_set_bare(&c,(rng>>16)%2)==CB_OK); break;
        case 6: assert(cb_core_reset_key(&c)==CB_OK); break;
        case 7: if (!(rng&0x10000)) cb_core_panic(&c); break;
        }
        for (unsigned p=0;p<CB_PAD_COUNT;p++) {
            cb_notes_t expected={0};
            if (c.held & (UINT32_C(1)<<p)) {
                assert(cb_core_preview(&c,(uint8_t)p,&expected)==CB_OK);
                assert(c.press_serial[p]<CB_PAD_COUNT);
            }
            equal_notes(&c.owned[p],expected.note,expected.count);
            for (unsigned note=0;note<128;note++) {
                unsigned owns=0;
                for (unsigned j=0;j<expected.count;j++) owns|=expected.note[j]==note;
                assert(o.claims[p][note]==owns);
            }
        }
        assert(cb_core_selected(&c)<CB_PAD_COUNT);
    }
    cb_core_panic(&c); assert(o.ons==o.offs && o.claims_on==o.claims_off);
    /* A long-held oldest pad stays correctly ordered across press counter wrap. */
    init(&c,&o); c.serial=UINT32_MAX;
    assert(cb_core_press(&c,0,100)==CB_OK);
    for (unsigned i=0;i<1000;i++) {
        assert(cb_core_press(&c,1,100)==CB_OK); cb_core_release(&c,1);
        assert(c.press_serial[0]==0 && cb_core_selected(&c)==0);
    }
    cb_core_panic(&c);
}
static void invalid_inputs(void) {
    cb_core_t c; output_t o; cb_notes_t n; cb_pad_memory_t m={0};
    init(&c,&o);
    assert(cb_core_press(&c,27,100)==CB_INVALID && cb_core_press(&c,0,0)==CB_INVALID);
    assert(cb_core_press(&c,0,128)==CB_INVALID && !c.held);
    assert(cb_core_preview(&c,255,&n)==CB_INVALID);
    assert(cb_core_set_pad(&c,27,&m)==CB_INVALID);
    assert(cb_core_set_pad(&c,0,NULL)==CB_INVALID);
    assert(cb_core_toggle(&c,0,0)==CB_INVALID && cb_core_toggle(&c,0,3)==CB_INVALID);
    assert(cb_core_toggle(&c,0,16)==CB_INVALID && cb_core_toggle(&c,27,1)==CB_INVALID);
    assert(cb_core_set_bare(&c,2)==CB_INVALID);
    cb_core_release(&c,255);
    m.octave=-4; assert(cb_chord_build(60,&m,0,&n)==CB_INVALID);
    m.octave=4; assert(cb_chord_build(60,&m,0,&n)==CB_INVALID);
    m.octave=0; m.inversion=5; assert(cb_chord_build(60,&m,0,&n)==CB_INVALID);
    m.inversion=0; assert(cb_chord_build(128,&m,0,&n)==CB_INVALID);
    assert(cb_chord_build(60,&m,2,&n)==CB_INVALID);
    assert(cb_chord_build(60,&m,0,NULL)==CB_INVALID);
    assert(!c.dirty && !o.ons && cb_core_selected(&c)==7);
}
int main(void) {
    table(); goldens(); modal_quartal(); transforms(); ownership(); serialization(); event_sequences(); invalid_inputs();
    printf("ChordBoy core: table, transforms, ownership, silent edits, panic, bank codec passed (core=%zu bank=%zu wire=%u bytes)\n",
        sizeof(cb_core_t),sizeof(cb_bank_t),(unsigned)CB_BANK_ENCODED_SIZE);
    return 0;
}
