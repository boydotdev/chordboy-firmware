/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_MOTION_H
#define CHORDBOY_MOTION_H
#include "chord_core.h"
#define CB_MOTION_NOTES (CB_MAX_NOTES * 3u)
enum { CB_ARP_UP, CB_ARP_DOWN, CB_ARP_UP_DOWN, CB_ARP_RANDOM, CB_ARP_AS_PLAYED, CB_ARP_CHORD };
enum { CB_STRUM_UP, CB_STRUM_DOWN, CB_STRUM_ALTERNATE };
typedef struct {
    cb_notes_t chord;
    uint8_t notes[CB_MOTION_NOTES], live[16];
    uint32_t gate[CB_MOTION_NOTES], gate_mask, due, step;
    uint8_t count, held, manual, started, reverse, velocity, rate_rem;
    int8_t wheel; /* strings at 0,2,4...; silent end stops at -1,2*n-1 */
} cb_motion_voice_t;
typedef struct {
    cb_motion_voice_t pad[CB_PAD_COUNT];
    cb_note_sink_t sink;
    cb_mode_t mode;
    cb_arp_t arp;
    cb_strum_t strum;
    uint32_t now, beat, random;
    uint8_t alternate, running;
} cb_motion_t;
void cb_motion_init(cb_motion_t *, const cb_note_sink_t *);
void cb_motion_panic(cb_motion_t *);
/* Reconcile once after each queued gesture; core owns harmony, motion owns output. */
void cb_motion_sync(cb_motion_t *, const cb_core_t *, const cb_settings_t *, uint32_t beat, uint8_t running);
void cb_motion_advance(cb_motion_t *, uint32_t frames);
void cb_motion_wheel(cb_motion_t *, uint8_t pad, int16_t detents);
uint8_t cb_motion_target(const cb_core_t *, uint32_t physical);
/* Output voice source (cb_voice_fn, context = cb_motion_t*): chord rank of a pad
 * note, 0 = lowest. Arp octave copies keep their chord tone's rank. */
uint8_t cb_motion_voice(void *, cb_owner_t, uint8_t note);
uint32_t cb_motion_interval(const cb_motion_t *);
void cb_motion_edit(cb_settings_t *, uint8_t arp, uint8_t knob, int16_t delta);
#endif
