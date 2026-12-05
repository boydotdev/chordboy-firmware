/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "chord_core.h"

/* Requirements: four panel bits; voicing behavior: Will's web original.
 * Keep intermediate duplicate notes until after inversion (web semantics). */
typedef struct { uint8_t count, interval[5]; const char *suffix; } cb_quality_t;
static const cb_quality_t cb_quality[16] = {
    {3,{0,4,7},""}, {3,{0,3,7},"m"},
    {4,{0,4,7,10},"7"}, {4,{0,3,7,10},"m7"},
    {4,{0,4,7,11},"maj7"}, {4,{0,3,7,11},"m(maj7)"},
    {3,{0,5,7},"sus4"}, {4,{0,3,6,10},"m7b5"},
    {4,{0,4,7,14},"add9"}, {4,{0,3,7,14},"m(add9)"},
    {5,{0,4,7,10,14},"9"}, {5,{0,3,7,10,14},"m9"},
    {5,{0,4,7,11,14},"maj9"}, {5,{0,3,7,11,14},"m(maj9)"},
    {5,{0,5,7,10,14},"9sus4"}, {4,{0,3,6,9},"dim7"}
};
/* The target toolchain is freestanding and has no string.h. These small bounded
 * copies also keep the module independent of platform libc declarations. */
static void cb_copy(void *destination,const void *source,size_t size) {
    uint8_t *d=destination; const uint8_t *s=source;
    for (size_t i=0;i<size;i++) d[i]=s[i];
}
static size_t cb_string_length(const char *s) {
    size_t n=0;
    while (s[n]) n++;
    return n;
}
static int cb_clamp_note(int n) { return n < 0 ? 0 : n > 127 ? 127 : n; }
static void cb_sort(int *a, unsigned n) {
    unsigned i,j;
    for (i=1;i<n;i++) {
        int v=a[i];
        for (j=i;j && a[j-1]>v;j--) a[j]=a[j-1];
        a[j]=v;
    }
}
cb_result_t cb_pad_validate(const cb_pad_memory_t *m) {
    return m && m->modifiers<16 && m->octave>=-3 && m->octave<=3 &&
        m->spread<=3 && m->inversion<=4 && m->voicing<CB_VOICING_COUNT ? CB_OK : CB_INVALID;
}
/* Preference order matters when a chord contains more than one candidate. */
static int cb_find_interval(const int *base, unsigned n, int root, int a, int b, int c) {
    int targets[3]={a,b,c};
    unsigned i,j;
    for (i=0;i<3;i++) if (targets[i]>=0)
        for (j=0;j<n;j++) if ((base[j]-root+120)%12==targets[i]) return base[j];
    return -1;
}
static cb_result_t cb_build(uint8_t root, const cb_pad_memory_t *m, uint8_t bare, cb_notes_t *out, uint8_t *tones) {
    int base[CB_MAX_NOTES], notes[CB_MAX_NOTES], r, third, fifth, seventh, ninth;
    unsigned i,n,k=0;
    const cb_quality_t *q;
    if (root>127 || !out || bare>1 || cb_pad_validate(m)!=CB_OK) return CB_INVALID;
    *out=(cb_notes_t){.count=0};
    r=root+12*m->octave;
    if (bare && !m->modifiers) {
        out->count=1; out->note[0]=(uint8_t)cb_clamp_note(r); return CB_OK;
    }
    q=&cb_quality[m->modifiers]; n=q->count;
    for (i=0;i<n;i++) base[i]=notes[i]=cb_clamp_note(r+q->interval[i]);
    r=base[0];
    third=cb_find_interval(base,n,r,4,3,-1);
    fifth=cb_find_interval(base,n,r,7,6,8);
    seventh=cb_find_interval(base,n,r,11,10,9);
    ninth=cb_find_interval(base,n,r,2,1,3);
    switch (m->voicing) {
    case CB_DROP2: case CB_DROP3:
        if (n>=4) notes[n-(m->voicing==CB_DROP2 ? 2:3)]-=12;
        break;
    case CB_ROOTLESS_A: case CB_ROOTLESS_B: {
        /* Match the web helpers' missing-note and natural-ninth fallbacks. */
        int chosen=m->voicing==CB_ROOTLESS_A ? third : seventh;
        if (m->voicing==CB_ROOTLESS_A) {
            if (third>0) notes[k++]=third;
            if (fifth>0) notes[k++]=fifth;
            if (seventh>0) notes[k++]=seventh;
        } else if (seventh>0) notes[k++]=seventh;
        if (ninth>0) notes[k++]=ninth;
        else if (m->voicing==CB_ROOTLESS_B || third>0) {
            int natural=cb_clamp_note(r+14), duplicate=0;
            for (i=0;i<k;i++) if (notes[i]%12==natural%12) duplicate=1;
            if (!duplicate) notes[k++]=natural;
        }
        if (m->voicing==CB_ROOTLESS_B) {
            if (third>0) notes[k++]=third;
            if (fifth>0) notes[k++]=fifth;
        }
        if (k>=3) {
            n=k; cb_sort(notes,n);
            if (chosen>0 && notes[0]!=chosen)
                for (i=1;i<n;i++) if (notes[i]==chosen) { notes[i]-=12; break; }
        } else cb_copy(notes,base,n*sizeof(*notes));
        break;
    }
    case CB_SHELL:
        notes[k++]=r;
        if (third>0) notes[k++]=third;
        if (seventh>0) notes[k++]=seventh;
        else {
            int sixth=cb_find_interval(base,n,r,9,-1,-1);
            if (sixth>0) notes[k++]=sixth;
        }
        if (k>=2) n=k; else cb_copy(notes,base,n*sizeof(*notes));
        break;
    case CB_QUARTAL: {
        uint8_t mask=m->modifiers;
        int minor=(mask==1 || mask==3 || mask==5 || mask==7 || mask==9 || mask==11 || mask==13);
        int dominant=(mask==2 || mask==3 || mask==10 || mask==11 || mask==14 || mask==15);
        int major=(mask==0 || mask==2 || mask==4 || mask==8 || mask==10 || mask==12);
        /* Rooted modal voicings: D G C F A reads as Dm11 without a bass
         * player. The web minor stack started a minor third above the root
         * and instead sounded an unrelated Ab colour. Sus9 uses D G C E A. */
        int start=minor ? 0 : dominant ? 10 : 0;
        n=(minor || (!dominant && major)) ? 5:4;
        for (i=0;i<4;i++) notes[i]=cb_clamp_note(r+start+5*(int)i);
        if (n==5) notes[4]=cb_clamp_note(r+start+19);
        if (mask==14) {
            static const uint8_t sus[5]={0,5,10,14,19};
            n=5; for(i=0;i<n;i++) notes[i]=cb_clamp_note(r+sus[i]);
        }
        break;
    }
    case CB_UPPER_STRUCTURE:
        third=cb_find_interval(base,n,r,4,-1,-1);
        seventh=cb_find_interval(base,n,r,10,11,-1);
        if (third>0) notes[k++]=third;
        if (seventh>0) notes[k++]=seventh;
        notes[k++]=r+3; notes[k++]=r+7; notes[k++]=r+10;
        if (k>=4) n=k; else cb_copy(notes,base,n*sizeof(*notes));
        break;
    default: break;
    }
    if (tones) *tones=(uint8_t)n;
    cb_sort(notes,n);
    for (i=1;i<n;i+=2) notes[i]+=12*m->spread;
    cb_sort(notes,n);
    /* Raise the ORIGINAL lowest notes, then sort once; no repeated resort. */
    for (i=0;i<m->inversion%n;i++) notes[i]+=12;
    cb_sort(notes,n);
    for (i=0;i<n;i++) {
        uint8_t note=(uint8_t)cb_clamp_note(notes[i]);
        if (!out->count || out->note[out->count-1]!=note) out->note[out->count++]=note;
    }
    return CB_OK;
}
cb_result_t cb_chord_build(uint8_t root, const cb_pad_memory_t *m, uint8_t bare, cb_notes_t *out) {
    return cb_build(root,m,bare,out,0);
}
uint8_t cb_chord_inversions(const cb_pad_memory_t *m) {
    cb_notes_t notes;
    uint8_t count=0;
    cb_pad_memory_t shape;
    if (cb_pad_validate(m)!=CB_OK) return 0;
    shape=*m; shape.octave=0; shape.spread=0; shape.inversion=0;
    cb_build(60,&shape,0,&notes,&count);
    return count;
}
cb_result_t cb_chord_name(uint8_t root, uint8_t modifiers, char *out, size_t size) {
    static const char *const names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    size_t a,b;
    if (!out || root>127 || modifiers>15) return CB_INVALID;
    a=cb_string_length(names[root%12]); b=cb_string_length(cb_quality[modifiers].suffix);
    if (size<=a+b) return CB_INVALID;
    cb_copy(out,names[root%12],a);
    cb_copy(out+a,cb_quality[modifiers].suffix,b+1);
    return CB_OK;
}
cb_result_t cb_bank_validate(const cb_bank_t *b) {
    unsigned i;
    if (!b) return CB_INVALID;
    for (i=0;i<CB_PAD_COUNT;i++) if (cb_pad_validate(&b->pad[i])!=CB_OK) return CB_INVALID;
    return CB_OK;
}
static int cb_has_note(const cb_notes_t *n,uint8_t pitch) {
    unsigned i;
    for (i=0;i<n->count;i++) if (n->note[i]==pitch) return 1;
    return 0;
}
static void cb_replace_owned(cb_core_t *c,uint8_t pad,const cb_notes_t *next) {
    cb_notes_t old=c->owned[pad];
    unsigned i;
    c->owned[pad]=*next;
    for (i=0;i<old.count;i++) if (!cb_has_note(next,old.note[i]) && c->sink.off)
        c->sink.off(c->sink.context,(cb_owner_t)(pad+1),old.note[i]);
    for (i=0;i<next->count;i++) if (!cb_has_note(&old,next->note[i]) && c->sink.on)
        c->sink.on(c->sink.context,(cb_owner_t)(pad+1),next->note[i],c->velocity[pad],0);
}
static void cb_revoice(cb_core_t *c,uint8_t pad) {
    cb_notes_t next;
    if (c->held & (UINT32_C(1)<<pad)) {
        (void)cb_core_preview(c,pad,&next); cb_replace_owned(c,pad,&next);
    }
}
void cb_core_init(cb_core_t *c,const cb_note_sink_t *sink) {
    *c=(cb_core_t){.selected_pad=7};
    if (sink) c->sink=*sink;
}
cb_result_t cb_core_set_bank(cb_core_t *c,const cb_bank_t *b) {
    if (cb_bank_validate(b)!=CB_OK) return CB_INVALID;
    if (c->held) return CB_BUSY;
    c->bank=*b; c->dirty=0; return CB_OK;
}
cb_result_t cb_core_set_pad(cb_core_t *c,uint8_t pad,const cb_pad_memory_t *m) {
    cb_pad_memory_t *old;
    if (pad>=CB_PAD_COUNT || cb_pad_validate(m)!=CB_OK) return CB_INVALID;
    old=&c->bank.pad[pad];
    if (old->modifiers==m->modifiers && old->octave==m->octave && old->spread==m->spread &&
        old->inversion==m->inversion && old->voicing==m->voicing) return CB_OK;
    *old=*m; c->dirty=1; cb_revoice(c,pad); return CB_OK;
}
cb_result_t cb_core_toggle(cb_core_t *c,uint8_t pad,uint8_t modifier) {
    cb_pad_memory_t m;
    if (pad>=CB_PAD_COUNT || !modifier || modifier>8 || (modifier&(modifier-1))) return CB_INVALID;
    m=c->bank.pad[pad]; m.modifiers^=modifier; return cb_core_set_pad(c,pad,&m);
}
cb_result_t cb_core_reset_key(cb_core_t *c) {
    const cb_pad_memory_t fresh={.modifiers=0};
    return cb_core_set_pad(c,c->selected_pad,&fresh);
}
cb_result_t cb_core_set_bare(cb_core_t *c,uint8_t enabled) {
    unsigned i;
    if (enabled>1) return CB_INVALID;
    if (c->bare_key==enabled) return CB_OK;
    c->bare_key=enabled;
    for (i=0;i<CB_PAD_COUNT;i++) cb_revoice(c,(uint8_t)i);
    return CB_OK; /* Bare Key is a setting, not a bank edit. */
}
cb_result_t cb_core_preview(const cb_core_t *c,uint8_t pad,cb_notes_t *out) {
    if (pad>=CB_PAD_COUNT) return CB_INVALID;
    return cb_chord_build((uint8_t)(CB_PAD_ROOT+pad),&c->bank.pad[pad],c->bare_key,out);
}
cb_result_t cb_core_press(cb_core_t *c,uint8_t pad,uint8_t velocity) {
    unsigned i;
    if (pad>=CB_PAD_COUNT || !velocity || velocity>127) return CB_INVALID;
    c->selected_pad=pad;
    if (c->held & (UINT32_C(1)<<pad)) return CB_OK; /* duplicate contact */
    /* Bounded ages avoid a uint32 serial rollover changing held-key priority. */
    for (i=0;i<CB_PAD_COUNT;i++) if (c->held & (UINT32_C(1)<<i)) c->press_serial[i]++;
    c->press_serial[pad]=0; c->serial++;
    c->velocity[pad]=velocity; c->held|=UINT32_C(1)<<pad;
    cb_revoice(c,pad); return CB_OK;
}
void cb_core_release(cb_core_t *c,uint8_t pad) {
    const cb_notes_t empty={.count=0};
    unsigned i; uint8_t latest=CB_NO_PAD; uint32_t age;
    if (pad>=CB_PAD_COUNT || !(c->held & (UINT32_C(1)<<pad))) return;
    cb_replace_owned(c,pad,&empty); c->held&=~(UINT32_C(1)<<pad);
    age=c->press_serial[pad];
    for (i=0;i<CB_PAD_COUNT;i++) if ((c->held & (UINT32_C(1)<<i)) && c->press_serial[i]>age)
        c->press_serial[i]--;
    if (c->selected_pad!=pad) return;
    for (i=0;i<CB_PAD_COUNT;i++) if (c->held & (UINT32_C(1)<<i))
        if (latest==CB_NO_PAD || c->press_serial[i]<c->press_serial[latest]) latest=(uint8_t)i;
    if (latest!=CB_NO_PAD) c->selected_pad=latest;
}
void cb_core_panic(cb_core_t *c) {
    const cb_notes_t empty={.count=0};
    unsigned i;
    for (i=0;i<CB_PAD_COUNT;i++) cb_replace_owned(c,(uint8_t)i,&empty);
    c->held=0;
}
uint8_t cb_core_selected(const cb_core_t *c) { return c->selected_pad; }

/* Stable payload, independent of struct padding, target ABI and signed char.
 * CRC is payload integrity; Felucca's outer A/B record remains the commit layer. */
static uint32_t cb_bank_crc(const uint8_t *data,size_t len) {
    uint32_t crc=UINT32_C(0xffffffff);
    size_t i; unsigned bit;
    for (i=0;i<len;i++) {
        crc^=data[i];
        for (bit=0;bit<8;bit++) crc=(crc>>1)^((crc&1) ? UINT32_C(0xedb88320):0);
    }
    return ~crc;
}
cb_result_t cb_bank_serialize(const cb_bank_t *bank,uint8_t *out,size_t size) {
    unsigned i; uint32_t crc;
    if (!out || size<CB_BANK_ENCODED_SIZE || cb_bank_validate(bank)!=CB_OK) return CB_INVALID;
    cb_copy(out,"CBKB",4); out[4]=CB_BANK_CODEC_VERSION; out[5]=0;
    out[6]=(uint8_t)CB_BANK_ENCODED_SIZE; out[7]=(uint8_t)(CB_BANK_ENCODED_SIZE>>8);
    for (i=0;i<CB_PAD_COUNT;i++) {
        const cb_pad_memory_t *m=&bank->pad[i]; uint8_t *p=out+8+5*i;
        p[0]=m->modifiers; p[1]=(uint8_t)m->octave; p[2]=m->spread; p[3]=m->inversion; p[4]=m->voicing;
    }
    crc=cb_bank_crc(out,CB_BANK_ENCODED_SIZE-4);
    for (i=0;i<4;i++) out[CB_BANK_ENCODED_SIZE-4+i]=(uint8_t)(crc>>(8*i));
    return CB_OK;
}
cb_result_t cb_bank_deserialize(cb_bank_t *out,const uint8_t *data,size_t size) {
    cb_bank_t bank; uint32_t crc=0; unsigned i;
    if (!out || !data || size!=CB_BANK_ENCODED_SIZE || data[0]!='C' || data[1]!='B' || data[2]!='K' || data[3]!='B' ||
        data[4]!=CB_BANK_CODEC_VERSION || data[5] ||
        ((unsigned)data[6]+((unsigned)data[7]<<8))!=size) return CB_INVALID;
    for (i=0;i<4;i++) crc|=(uint32_t)data[size-4+i]<<(8*i);
    if (crc!=cb_bank_crc(data,size-4)) return CB_INVALID;
    for (i=0;i<CB_PAD_COUNT;i++) {
        const uint8_t *p=data+8+5*i;
        /* Decode two's-complement octave without implementation-defined casts. */
        int octave=p[1]<128 ? p[1] : (int)p[1]-256;
        if (octave < -3 || octave > 3) return CB_INVALID;
        bank.pad[i]=(cb_pad_memory_t){p[0],(int8_t)octave,p[2],p[3],p[4]};
    }
    if (cb_bank_validate(&bank)!=CB_OK) return CB_INVALID;
    *out=bank; return CB_OK;
}
