/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "clock.h"
static uint32_t clk_pos, cb_clock_step, cb_clock_out_phase;
static void motion_begin(void) {}
static void seq_start(void)
{
    song.playing = 1;
    clk_pos = 0;
}
static void seq_stop(void)
{
    song.playing = 0;
    cb_app_panic();
}
#include "../src/midi_clock.c"
uint32_t cb_clock_frames(void) { return cb_clock_step; }
uint32_t cb_clock_beat_samples(void) { return beat_samples(); }
uint16_t cb_clock_bpm(void) { return (uint16_t)song.g[G_BPM]; }
uint8_t cb_clock_running(void) { return !song.g[G_CLOCK] || song.playing; }
static void events_block(uint32_t n)
{
    if (cb_flash_busy) return; /* Preserve input until the quiet main-loop transaction ends. */
    uint32_t i, mode = (uint32_t)song.g[G_CLOCK];
    if (midi_clock.mode != mode) {
        seq_stop();
        memset(&midi_clock, 0, sizeof midi_clock);
        midi_clock.mode = (uint8_t)mode;
        midi_beat_samples = 0;
    }
    if (midi_in_overflow) {
        mi_r = mi_w;
        midi_in_overflow = 0;
        cb_app_panic();
    }
    while (mi_r != mi_w) {
        uint32_t at = mi_r % MQ, p = midi_in_q[at], ms = midi_in_ms[at];
        uint8_t s = (uint8_t)(p >> 8), source = midi_in_source[at];
        mi_r++;
        if (s >= 0xF8) {
            if (mode == source) {
                if (s == 0xF8)
                    midi_clock_pulse(ms);
                else
                    midi_clock_transport(s, ms);
            }
        } else
            cb_output_midi(source, s, (uint8_t)(p >> 16) & 127, (uint8_t)(p >> 24) & 127);
    }
    cb_clock_step = n;
    if (mode) {
        cb_clock_step = 0;
        if (song.playing) {
            if (fm1_ms - (midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms) > 500u)
                seq_stop();
            else
                cb_clock_step = midi_clock_advance(fm1_ms);
        }
    } else {
        cb_clock_out_phase += n * 24u;
        while (cb_clock_out_phase >= beat_samples()) {
            cb_clock_out_phase -= beat_samples();
            cb_platform_midi(0xF8, 0, 0);
        }
    }
    cb_app_control(cb_clock_frames(), fm1_ms);
    for (i = 0; i < NPART; i++)
        engine_block(&trk[i]);
    cb_fx_smooth();
    cb_sound_pending();
    cb_midi_drain();
}
