/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#ifndef CHORDBOY_CLOCK_H
#define CHORDBOY_CLOCK_H
#include <stdint.h>
/* Audio context; advanced sample count honors measured external clock and stops
 * after 500 ms loss. Motion consumes these clock frames and the measured beat length. */
uint32_t cb_clock_frames(void);
uint32_t cb_clock_beat_samples(void);
uint8_t cb_clock_running(void);
uint16_t cb_clock_bpm(void); /* internal or measured external tempo */
#endif
