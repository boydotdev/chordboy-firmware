/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_CHORD_CORE_H
#define CHORDBOY_CHORD_CORE_H
#include "types.h"
#include <stddef.h>
/* Pure C, caller-owned storage, no HAL/Felucca/global state or allocation.
 * One execution context owns a core. Main-loop edits must cross the app queue.
 * Task 2443 owns this header and chord_core.c; add fields without changing the sink contract. */
typedef struct {
    cb_bank_t bank;
    cb_note_sink_t sink;
    cb_notes_t owned[CB_PAD_COUNT];
    uint32_t held;
    uint32_t press_serial[CB_PAD_COUNT], serial; /* held ages (0=newest), total presses */
    uint8_t velocity[CB_PAD_COUNT], selected_pad, bare_key;
    uint8_t dirty; /* actual bank edits only; clear after a successful quiet save */
} cb_core_t;
/* Build takes a MIDI root before the pad octave offset. Out is sorted/unique.
 * Inversion is stored 0..4 and wraps by styled note count before final dedup. */
cb_result_t cb_pad_validate(const cb_pad_memory_t *);
cb_result_t cb_chord_build(uint8_t root, const cb_pad_memory_t *, uint8_t bare, cb_notes_t *);
/* Styled tone count BEFORE clamp/dedup: inversion detents wrap by this count. */
uint8_t cb_chord_inversions(const cb_pad_memory_t *);
/* ASCII sharps; major triad has no suffix. Failure leaves the buffer untouched. */
cb_result_t cb_chord_name(uint8_t root, uint8_t modifiers, char *, size_t);
cb_result_t cb_bank_validate(const cb_bank_t *);
#define CB_BANK_CODEC_VERSION 1u
#define CB_BANK_ENCODED_SIZE (8u + 5u * CB_PAD_COUNT + 4u)
cb_result_t cb_bank_serialize(const cb_bank_t *, uint8_t *, size_t capacity);
cb_result_t cb_bank_deserialize(cb_bank_t *, const uint8_t *, size_t length);
cb_result_t cb_core_reset_key(cb_core_t *); /* selected pad; revoice if held */
void cb_core_init(cb_core_t *, const cb_note_sink_t *);
cb_result_t cb_core_set_bank(cb_core_t *, const cb_bank_t *); /* quiet only; validate before replacing */
cb_result_t cb_core_set_pad(cb_core_t *, uint8_t pad, const cb_pad_memory_t *); /* diff owned notes if held */
cb_result_t cb_core_toggle(cb_core_t *, uint8_t pad, uint8_t modifier);
cb_result_t cb_core_set_bare(cb_core_t *, uint8_t enabled);
cb_result_t cb_core_preview(const cb_core_t *, uint8_t pad, cb_notes_t *);
cb_result_t cb_core_press(cb_core_t *, uint8_t pad, uint8_t velocity);
void cb_core_release(cb_core_t *, uint8_t pad); /* releases recorded ownership, not a rebuilt chord */
void cb_core_panic(cb_core_t *); /* all pad ownership off, held=0; memories unchanged */
uint8_t cb_core_selected(const cb_core_t *); /* latest held, falls back; last selected when none */
#endif
