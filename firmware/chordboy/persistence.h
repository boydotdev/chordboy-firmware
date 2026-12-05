/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_PERSISTENCE_H
#define CHORDBOY_PERSISTENCE_H
#include "chord_core.h"
#define CB_BANK_SCHEMA 1u
#define CB_SETTINGS_SCHEMA 1u
#define CB_SETTINGS_SIZE 360u
#define CB_STORE_BANK 0u
#define CB_STORE_SESSION 1u
#define CB_STORE_PATCH0 2u
#define CB_STORE_PATCH1 3u
#define CB_PATCH_BANK_SIZE 3080u
#define CB_STORE_ROUTE 6u   /* CBRT MIDI routing matrix, saved with the session */
#define CB_ROUTE_SIZE 28u
/* Hooks are main-loop only. Backend uses Felucca commit-last verified A/B. */
int cb_store_read(uint8_t object, void *data, uint32_t capacity);
int cb_store_write(uint8_t object, const void *data, uint32_t length);
cb_result_t cb_settings_encode(const cb_settings_t *, uint8_t *, uint32_t);
cb_result_t cb_settings_decode(cb_settings_t *, const uint8_t *, uint32_t);
cb_result_t cb_persistence_load_bank(cb_bank_t *);
cb_result_t cb_persistence_save_bank(const cb_bank_t *);
cb_result_t cb_persistence_load_settings(cb_settings_t *);
cb_result_t cb_persistence_save_settings(const cb_settings_t *);
cb_result_t cb_route_encode(const cb_route_t *, uint8_t *, uint32_t);
cb_result_t cb_route_decode(cb_route_t *, const uint8_t *, uint32_t);
cb_result_t cb_persistence_load_route(cb_route_t *);
cb_result_t cb_persistence_save_route(const cb_route_t *);
/* Scheduler: a long/unreliable service gap restarts the quiet interval. */
typedef struct { uint32_t edit, audio, service, write; uint8_t started, wrote; } cb_save_clock_t;
uint8_t cb_save_due(cb_save_clock_t *, uint32_t now, uint8_t dirty, uint8_t quiet, uint8_t guarded);
void cb_persistence_service(uint32_t now_ms, uint8_t audio_quiet);
#endif
