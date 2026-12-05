/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_PLATFORM_H
#define CHORDBOY_PLATFORM_H
#include "types.h"
#include "screen.h"
/* These hooks are called only at a control boundary, except screen locking. */
void cb_platform_note(uint8_t on, uint8_t note, uint8_t velocity);
void cb_platform_midi(uint8_t status, uint8_t a, uint8_t b);
void cb_platform_silence(void);
uint32_t cb_platform_audio_revision(void); /* catches brief activity between service polls */
uint8_t cb_platform_quiet(void); /* main-loop snapshot: no owners or live voices */
cb_result_t cb_platform_validate_settings(const cb_settings_t *);
cb_result_t cb_platform_sound(const cb_sound_t *);
cb_result_t cb_platform_globals(const cb_settings_t *);
void cb_platform_bend(int16_t value);
void cb_platform_cc(uint8_t cc, uint8_t value);
uint32_t cb_platform_lock(void);
void cb_platform_unlock(uint32_t state);
void cb_platform_names(char *engine, char *preset);
uint8_t cb_platform_browse_ready(int16_t delta, uint8_t engine);
void cb_platform_browse(int16_t delta, uint8_t engine);
void cb_platform_fx_page(int16_t delta);
void cb_platform_fx_action(uint8_t action); /* 0 cancel, 1 undo, 2 save/confirm */
void cb_platform_fx_snapshot(cb_screen_t *);
void cb_platform_patch_service(uint8_t allowed);
void cb_platform_patch_boot(void);
void cb_platform_fx_edit(uint8_t knob, int16_t detents); /* 0..3 FX; 4..7 focused envelope editor */
void cb_platform_fx_send(uint8_t knob, int16_t detents); /* browser SENDS, preserve FX page */
void cb_platform_fx_values(int16_t values[4]);
void cb_platform_capture(cb_settings_t *); /* sound/FX snapshot under control lock */
#endif
