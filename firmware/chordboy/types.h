/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_TYPES_H
#define CHORDBOY_TYPES_H
#include <stdint.h>
#define CB_PAD_COUNT 27u
#define CB_PAD_ROOT 53u /* pad 0 = F3; pad 26 = G5 */
#define CB_MAX_NOTES 8u
#define CB_NO_PAD 255u
#define CB_SOUND_PARAM_CAP 128u
#define CB_GLOBAL_PARAM_CAP 32u
typedef enum { CB_OK, CB_INVALID, CB_UNAVAILABLE, CB_BUSY, CB_IO_ERROR } cb_result_t;
/* Ownership is independent of pitch. 0 is invalid, pads are 1..27.
 * USB: 0x100 + channel*128 + note; TRS: 0x900 + channel*128 + note.
 * A sink is copied, not retained by address. Its context must outlive the core. */
typedef uint16_t cb_owner_t;
typedef struct {
    void *context;
    void (*on)(void *, cb_owner_t, uint8_t note, uint8_t velocity, uint8_t retrigger);
    void (*off)(void *, cb_owner_t, uint8_t note);
} cb_note_sink_t;
enum { CB_MOD_MINOR=1u, CB_MOD_DOM7=2u, CB_MOD_MAJ7=4u, CB_MOD_NINTH=8u };
typedef enum { CB_CLOSE, CB_DROP2, CB_DROP3, CB_ROOTLESS_A, CB_ROOTLESS_B,
               CB_SHELL, CB_QUARTAL, CB_UPPER_STRUCTURE, CB_VOICING_COUNT } cb_voicing_t;
typedef struct {
    uint8_t modifiers; /* 0..15: FX/SEL/ENV/LFO bits */
    int8_t octave;     /* -3..3 */
    uint8_t spread;    /* 0..3 */
    uint8_t inversion; /* 0..4 */
    uint8_t voicing;   /* cb_voicing_t */
} cb_pad_memory_t;
typedef struct { cb_pad_memory_t pad[CB_PAD_COUNT]; } cb_bank_t;
typedef struct { uint8_t count, note[CB_MAX_NOTES]; } cb_notes_t;
typedef enum { CB_MODE_OFF, CB_MODE_ARP, CB_MODE_STRUM, CB_MODE_NONE } cb_mode_t;
typedef struct { uint8_t rate, pattern, gate_percent, octaves; } cb_arp_t;
typedef struct { uint16_t interval_ms; uint8_t direction, human_percent, let_ring; } cb_strum_t;
typedef struct {
    uint8_t engine, preset;
    uint8_t live_fx; /* transient control request; never serialized */
    uint8_t fx_origin_valid, user_slot;
    int16_t fx_original[9];
    char source_name[13]; /* optional CBS1 metadata in unused parameter bytes */
    uint16_t param_count;
    int16_t param[CB_SOUND_PARAM_CAP]; /* adapter maps Felucca P_*; never truncate */
} cb_sound_t;
/* MIDI Out MATRIX: each destination sends the chord voices in its mask on its channel. */
#define CB_ROUTE_COUNT 8u
typedef struct { uint8_t channel, voices; } cb_route_t; /* channel 0..15, voices bit v = voice v+1 */
typedef struct {
    uint8_t bare_key, velocity, midi_channel, midi_in_channel; /* input 0..15, 16 = omni */
    uint8_t midi_out, clock_source, motion, atmosphere, usb_audio_rate; /* clock 0 internal, 1 USB, 2 TRS */
    uint16_t bpm, hold_ms;
    cb_mode_t mode;
    cb_arp_t arp;
    cb_strum_t strum;
    cb_sound_t sound;
    uint16_t global_count;
    int16_t global[CB_GLOBAL_PARAM_CAP]; /* Felucca FX/global adapter fields */
    cb_route_t route[CB_ROUTE_COUNT]; /* not in CBS1: own CBRT record, saved with the session */
} cb_settings_t;
#endif
