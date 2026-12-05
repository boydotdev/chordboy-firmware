/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_APP_H
#define CHORDBOY_APP_H
#include "chord_core.h"
#include "input.h"
#include "screen.h"
/* Audio control context owns performance state. The core held mask includes
 * latched owners; the screen held_pads mask is physical. motion.c owns scheduled output without putting modes into the chord core. */
void cb_app_init(void);
void cb_app_control(uint32_t frames, uint32_t now_ms); /* bounded audio-context event/scheduler work */
void cb_app_service(uint32_t now_ms); /* main-loop persistence and UI */
void cb_app_screen(cb_screen_t *); /* coherent snapshot for host/UI */
#endif
