/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_OUTPUT_H
#define CHORDBOY_OUTPUT_H
#include "types.h"
/* Audio-context adapter: engine voice budget/stealing and MIDI share ownership.
 * Aggregate owner claims by channel/pitch: final release alone emits note-off.
 * retrigger=1 permits an explicit pluck of an already-owned pitch.
 * Incoming USB/TRS notes play sound without echoing to their source. */
cb_note_sink_t cb_output_sink(void);
/* settings.midi_out: 0 off, 1 one channel, 2 PATCHBOY. PATCHBOY sends a pad note's
 * chord voice r (0 = lowest tone, max CB_MAX_NOTES-1) on (midi_channel + r) mod 16,
 * so a multitimbral synth plays each voice on its own part. The voice is fixed at
 * note-on; its release and retrigger stay on that channel. Without a source,
 * every note is voice 0. */
#define CB_MIDI_OUT_PATCHBOY 2u
/* settings.midi_out 3 = MATRIX: a voice sends on every routed destination's channel;
 * several voices may share a channel. Counts are kept per channel and pitch. */
#define CB_MIDI_OUT_MATRIX 3u
typedef uint8_t (*cb_voice_fn)(void *, cb_owner_t, uint8_t note);
void cb_output_voice_source(cb_voice_fn, void *context);
cb_result_t cb_output_sound(const cb_sound_t *); /* load releases claims; live_fx only updates smoothed FX targets */
cb_result_t cb_output_globals(const cb_settings_t *);
void cb_output_midi(uint8_t source, uint8_t status, uint8_t d1, uint8_t d2);
void cb_output_panic(void); /* local voices, sustain, queues and MIDI CC123/120 */
void cb_output_pitches(uint8_t bits[16]); /* logical local claims, including stolen voices */
#endif
