/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_SEQ_H
#define CHORDBOY_SEQ_H
#include "types.h"
/* Chord-step sequencer. A step names one of the 27 keys (its chord is the key's
 * current recipe when the step fires), a rest, or a tie that keeps the previous
 * step's chord held. The player presses/releases keys through a sink, so
 * sequenced chords go through ARP/STRUM exactly like a held key.
 * Pure: no HAL, no Felucca, no storage. app.c owns the instances. */
#define CB_SEQ_STEPS 64u
#define CB_SEQ_DEFAULT_LENGTH 16u
#define CB_SEQ_REST 0xFEu
#define CB_SEQ_TIE 0xFFu
enum { CB_SEQ_RATE_4, CB_SEQ_RATE_8, CB_SEQ_RATE_16, CB_SEQ_RATE_COUNT };
typedef struct { uint8_t length, rate, step[CB_SEQ_STEPS]; } cb_seq_t;
/* Store: record 0 is the current keys' sequence, 1..16 follow user slots 01..16. */
#define CB_SEQ_RECORDS 17u
#define CB_SEQ_RECORD_SIZE (2u + CB_SEQ_STEPS)
#define CB_SEQ_STORE_SIZE (8u + CB_SEQ_RECORDS * CB_SEQ_RECORD_SIZE + 4u)
#define CB_STORE_SEQ 5u
typedef struct {
    void *context;
    void (*press)(void *, uint8_t pad);
    void (*release)(void *, uint8_t pad);
} cb_seq_sink_t;
typedef struct {
    uint8_t playing, pos, sounding; /* sounding: key held by the sequencer or CB_NO_PAD */
    uint8_t rec_pad, rec_step;      /* live take: key still held, step it was written to */
    uint32_t phase;                 /* frames*steps-per-beat into the current step */
} cb_seq_player_t;
void cb_seq_clear(cb_seq_t *);                  /* 16 steps of rest at 1/16 */
cb_result_t cb_seq_validate(const cb_seq_t *);
uint8_t cb_seq_empty(const cb_seq_t *);         /* no key steps */
cb_result_t cb_seq_store_encode(const cb_seq_t *records, uint8_t *, uint32_t);
cb_result_t cb_seq_store_decode(cb_seq_t *records, const uint8_t *, uint32_t);
void cb_seq_player_init(cb_seq_player_t *);
void cb_seq_start(cb_seq_player_t *, const cb_seq_t *, const cb_seq_sink_t *); /* step 1 fires now */
void cb_seq_stop(cb_seq_player_t *, const cb_seq_sink_t *);
/* Advance by audio frames at `beat` frames per quarter note; fires each step boundary.
 * While a live take's key is held, steps it crosses are written as ties first. */
void cb_seq_advance(cb_seq_player_t *, cb_seq_t *, const cb_seq_sink_t *, uint32_t frames, uint32_t beat);
/* Live recording: write `pad` to the nearest step (current step in its first half,
 * otherwise the next one). Returns the step written. */
uint8_t cb_seq_record(cb_seq_player_t *, cb_seq_t *, const cb_seq_sink_t *, uint8_t pad, uint32_t beat);
void cb_seq_record_release(cb_seq_player_t *, uint8_t pad);
/* Panic/sound reload dropped every held key: forget ownership without callbacks. */
void cb_seq_forget(cb_seq_player_t *);
#endif
