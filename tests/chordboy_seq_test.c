/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/chordboy/chord_core.c"
#include "../firmware/chordboy/persistence.c"
#include "../firmware/chordboy/seq.c"
int cb_store_read(uint8_t o, void *p, uint32_t n) { (void)o; (void)p; (void)n; return -1; }
int cb_store_write(uint8_t o, const void *p, uint32_t n) { (void)o; (void)p; (void)n; return -1; }
static struct { uint8_t on, pad; } ev[512];
static uint32_t nev;
static uint8_t held[CB_PAD_COUNT], phys[CB_PAD_COUNT];
/* Mirrors app.c: a key the player physically holds is never released by the
 * sequencer, and pressing an already-held key is a no-op in the core. */
static void press(void *c, uint8_t pad) { (void)c; assert(nev < 512 && (phys[pad] || !held[pad])); held[pad] = 1; ev[nev].on = 1; ev[nev++].pad = pad; }
static void release(void *c, uint8_t pad) { (void)c; assert(nev < 512 && held[pad]); if (!phys[pad]) held[pad] = 0; ev[nev].on = 0; ev[nev++].pad = pad; }
static const cb_seq_sink_t sink = {0, press, release};
#define BEAT 22050u /* 120 BPM at 44.1 kHz */
static void reset(void) { nev = 0; memset(held, 0, sizeof held); memset(phys, 0, sizeof phys); }
int main(void)
{
    cb_seq_t s, store[CB_SEQ_RECORDS], back[CB_SEQ_RECORDS];
    cb_seq_player_t p;
    uint8_t buf[CB_SEQ_STORE_SIZE];
    uint32_t i;
    /* Model defaults and validation. */
    cb_seq_clear(&s);
    assert(s.length == 16 && s.rate == CB_SEQ_RATE_16 && cb_seq_empty(&s) && cb_seq_validate(&s) == CB_OK);
    s.step[3] = 27; assert(cb_seq_validate(&s) == CB_INVALID);
    s.step[3] = CB_SEQ_TIE; assert(cb_seq_validate(&s) == CB_OK);
    s.length = 0; assert(cb_seq_validate(&s) == CB_INVALID);
    s.length = 65; assert(cb_seq_validate(&s) == CB_INVALID);
    s.length = 64; s.rate = 3; assert(cb_seq_validate(&s) == CB_INVALID);
    /* Store codec round trip, CRC and field rejection. */
    for (i = 0; i < CB_SEQ_RECORDS; i++) { cb_seq_clear(&store[i]); store[i].length = (uint8_t)(i + 1); store[i].rate = (uint8_t)(i % 3); store[i].step[0] = (uint8_t)(i % 27); }
    store[16].step[63] = CB_SEQ_TIE;
    assert(CB_SEQ_STORE_SIZE == 1134);
    assert(cb_seq_store_encode(store, buf, sizeof buf) == CB_OK && !memcmp(buf, "CBSQ", 4));
    assert(cb_seq_store_decode(back, buf, sizeof buf) == CB_OK && !memcmp(store, back, sizeof back));
    assert(cb_seq_store_decode(back, buf, sizeof buf - 1) == CB_INVALID);
    buf[100] ^= 1; assert(cb_seq_store_decode(back, buf, sizeof buf) == CB_INVALID); buf[100] ^= 1;
    buf[8] = 0; cb_put32(buf + sizeof buf - 4, cb_record_crc(buf, sizeof buf - 4));
    memcpy(back, store, sizeof back); back[5].length = 9;
    assert(cb_seq_store_decode(back, buf, sizeof buf) == CB_INVALID && back[5].length == 9); /* untouched on failure */
    store[2].step[1] = 30; assert(cb_seq_store_encode(store, buf, sizeof buf) == CB_INVALID);

    /* Playback: 1/16 at 120 BPM = 5512.5 frames per step; key, tie, rest, retrigger, loop. */
    cb_seq_clear(&s); s.length = 4;
    s.step[0] = 7; s.step[1] = CB_SEQ_TIE; s.step[2] = CB_SEQ_REST; s.step[3] = 7;
    reset(); cb_seq_player_init(&p);
    cb_seq_start(&p, &s, &sink);
    assert(nev == 1 && ev[0].on && ev[0].pad == 7 && p.sounding == 7);
    cb_seq_advance(&p, &s, &sink, 5512, BEAT); assert(nev == 1 && p.pos == 0); /* just short of step 2 */
    cb_seq_advance(&p, &s, &sink, 1, BEAT); assert(nev == 1 && p.pos == 1);     /* tie holds */
    cb_seq_advance(&p, &s, &sink, 5513, BEAT); assert(nev == 2 && !ev[1].on && p.pos == 2 && p.sounding == CB_NO_PAD);
    cb_seq_advance(&p, &s, &sink, 5513, BEAT); assert(nev == 3 && ev[2].on && p.pos == 3);
    cb_seq_advance(&p, &s, &sink, 5513, BEAT); /* loop to step 1: same key retriggers */
    assert(nev == 5 && !ev[3].on && ev[4].on && ev[4].pad == 7 && p.pos == 0);
    /* Rates: 1/4 is four times as long as 1/16. */
    p.phase = 0; s.rate = CB_SEQ_RATE_4; cb_seq_advance(&p, &s, &sink, BEAT - 1, BEAT); assert(p.pos == 0);
    cb_seq_advance(&p, &s, &sink, 1, BEAT); assert(p.pos == 1);
    s.rate = CB_SEQ_RATE_8; cb_seq_advance(&p, &s, &sink, BEAT / 2, BEAT); assert(p.pos == 2);
    /* Length shortened under the playhead wraps cleanly; huge blocks are bounded. */
    s.rate = CB_SEQ_RATE_16; s.length = 2; p.pos = 3;
    cb_seq_advance(&p, &s, &sink, 1, BEAT); assert(p.pos == 0);
    cb_seq_advance(&p, &s, &sink, 0xFFFFFFu, BEAT); assert(p.pos < 2 && p.phase < BEAT);
    cb_seq_stop(&p, &sink);
    for (i = 0; i < CB_PAD_COUNT; i++) assert(!held[i]);
    assert(!p.playing && p.sounding == CB_NO_PAD);
    cb_seq_advance(&p, &s, &sink, BEAT, BEAT); assert(!p.playing);

    /* Live recording snaps to the nearest step and ties a held key across steps. */
    cb_seq_clear(&s); s.length = 8; s.step[0] = 2; s.step[1] = 3;
    reset(); cb_seq_player_init(&p); cb_seq_start(&p, &s, &sink); /* plays key 2 */
    cb_seq_advance(&p, &s, &sink, 1000, BEAT);                    /* early in step 1 */
    held[9] = phys[9] = 1; /* the player physically pressed key 9 (app pressed it in the core) */
    assert(cb_seq_record(&p, &s, &sink, 9, BEAT) == 0 && s.step[0] == 9 && p.sounding == 9);
    assert(!held[2]); /* the step's old chord was replaced */
    cb_seq_advance(&p, &s, &sink, 5513, BEAT);   /* step 2 crossed while 9 is held → tie */
    assert(s.step[1] == CB_SEQ_TIE && p.sounding == 9);
    cb_seq_record_release(&p, 9); phys[9] = 0;
    cb_seq_advance(&p, &s, &sink, 5513, BEAT);   /* released: step 3 keeps its content (rest) */
    assert(s.step[2] == CB_SEQ_REST && p.sounding == CB_NO_PAD);
    cb_seq_advance(&p, &s, &sink, 4000, BEAT);   /* late in step 3: snaps to step 4 */
    assert(cb_seq_record(&p, &s, &sink, 11, BEAT) == 3 && s.step[3] == 11 && p.sounding == CB_NO_PAD);
    held[11] = phys[11] = 1;                     /* the player holds key 11 into step 4 */
    cb_seq_advance(&p, &s, &sink, 1513, BEAT);   /* boundary: the sequencer takes key 11 */
    assert(p.pos == 3 && p.sounding == 11);
    cb_seq_forget(&p); assert(p.sounding == CB_NO_PAD && p.rec_pad == CB_NO_PAD);
    puts("ChordBoy sequencer: defaults/validation, CBSQ codec, key/tie/rest/retrigger/loop, rates, "
         "length wrap, bounded catch-up, stop, live snap/tie recording PASS");
    return 0;
}
