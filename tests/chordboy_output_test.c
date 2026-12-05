/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "../firmware/chordboy/output.c"
#include <assert.h>
#include <stdio.h>
static uint32_t on[128], off[128], m_on[128], m_off[128], silenced;
static uint32_t c_on[16][128], c_off[16][128], c_cc123[16];
void cb_platform_note(uint8_t v, uint8_t n, uint8_t vel)
{
    (void)vel;
    if (v)
        on[n]++;
    else
        off[n]++;
}
void cb_platform_midi(uint8_t s, uint8_t a, uint8_t b)
{
    (void)b;
    if ((s & 0xF0) == 0x90)
        m_on[a]++, c_on[s & 15][a]++;
    if ((s & 0xF0) == 0x80)
        m_off[a]++, c_off[s & 15][a]++;
    if ((s & 0xF0) == 0xB0 && a == 123)
        c_cc123[s & 15]++;
}
/* Fake chord-rank source: rank = note - 70 for test pitches 70..79, 9 = clamp. */
static uint8_t fake_voice(void *ctx, cb_owner_t owner, uint8_t n)
{
    (void)ctx;
    (void)owner;
    return n >= 80 ? 12u : (uint8_t)(n - 70u);
}
void cb_platform_silence(void) { silenced++; }
cb_result_t cb_platform_sound(const cb_sound_t *s)
{
    (void)s;
    return CB_OK;
}
cb_result_t cb_platform_globals(const cb_settings_t *s)
{
    (void)s;
    return CB_OK;
}
void cb_platform_bend(int16_t v) { (void)v; }
void cb_platform_cc(uint8_t c, uint8_t v)
{
    (void)c;
    (void)v;
}
int main(void)
{
    cb_note_sink_t sink = cb_output_sink();
    cb_settings_t settings = {0};
    sink.on(0, 1, 60, 100, 0);
    sink.on(0, 2, 60, 90, 0);
    assert(on[60] == 1 && m_on[60] == 1);
    sink.off(0, 1, 60);
    assert(!off[60] && !m_off[60]);
    sink.off(0, 2, 60);
    assert(off[60] == 1 && m_off[60] == 1);
    sink.on(0, 1, 61, 100, 0);
    cb_output_midi(1, 0x90, 61, 100);
    sink.off(0, 1, 61);
    assert(!off[61] && m_off[61] == 1);
    cb_output_midi(1, 0x80, 61, 0);
    assert(off[61] == 1 && m_on[61] == 1);
    cb_output_midi(1, 0x9F, 62, 100);
    cb_output_midi(2, 0x9F, 62, 100);
    assert(on[62] == 1 && !m_on[62]);
    cb_output_midi(1, 0x8F, 62, 0);
    assert(!off[62]);
    cb_output_midi(2, 0x8F, 62, 0);
    assert(off[62] == 1);
    cb_output_midi(2, 0xB0, 64, 127);
    cb_output_midi(2, 0x90, 63, 100);
    cb_output_midi(2, 0x80, 63, 0);
    assert(!off[63]);
    cb_output_midi(2, 0xB0, 64, 0);
    assert(off[63] == 1);
    sink.on(0, 3, 64, 100, 0);
    sink.on(0, 3, 64, 100, 1);
    assert(on[64] == 2 && off[64] == 1 && m_on[64] == 2 && m_off[64] == 1);
    sink.off(0, 3, 64);
    assert(off[64] == 2 && m_off[64] == 2);
    sink.on(0, 1, 65, 100, 0);
    cb_output_panic();
    assert(m_off[65] == 1 && silenced);
    sink.off(0, 1, 65);
    assert(m_off[65] == 1);
    settings.midi_in_channel = 2;
    settings.bpm = 120;
    settings.midi_out = 1;
    assert(cb_output_globals(&settings) == CB_OK);
    cb_output_midi(1, 0x90, 66, 100);
    assert(!on[66]);
    cb_output_midi(1, 0x92, 66, 100);
    assert(on[66] == 1 && !m_on[66]);
    cb_output_midi(1, 0xB2, 123, 0);
    assert(off[66] == 1);
    /* PATCHBOY: chord voice r → channel base+r, fixed at note-on. */
    cb_output_voice_source(fake_voice, 0);
    settings.midi_in_channel = 16;
    settings.midi_channel = 10;
    settings.midi_out = CB_MIDI_OUT_PATCHBOY;
    assert(cb_output_globals(&settings) == CB_OK);
    sink.on(0, 1, 70, 100, 0);
    sink.on(0, 1, 72, 100, 0);
    sink.on(0, 1, 77, 100, 0);
    assert(c_on[10][70] == 1 && c_on[12][72] == 1 && c_on[1][77] == 1); /* 10+7 wraps to 1 */
    sink.on(0, 1, 84, 100, 0); /* out-of-range rank clamps to the last voice */
    assert(c_on[1][84] == 1);
    sink.on(0, 1, 72, 100, 1); /* retrigger stays on its voice channel */
    assert(c_off[12][72] == 1 && c_on[12][72] == 2);
    sink.off(0, 1, 72);
    assert(c_off[12][72] == 2);
    cb_output_voice_source(0, 0); /* source missing: new claims fall to voice 0 */
    sink.on(0, 2, 70, 100, 0);
    assert(c_on[10][70] == 1); /* same pitch, same voice channel: shared claim */
    sink.off(0, 1, 70);
    assert(!c_off[10][70]);
    sink.off(0, 2, 70);
    assert(c_off[10][70] == 1);
    cb_output_voice_source(fake_voice, 0);
    sink.on(0, 3, 71, 100, 0);
    for (uint32_t c = 0; c < 16; c++)
        c_cc123[c] = 0;
    cb_output_panic(); /* note-offs on each voice channel, then CC123 on all eight */
    assert(c_off[11][71] == 1 && c_off[1][77] == 1 && c_off[1][84] == 1);
    for (uint32_t c = 0; c < 16; c++)
        assert(c_cc123[c] == ((c >= 10 || c <= 1) ? 1u : 0u));
    sink.on(0, 3, 71, 100, 0);
    settings.midi_out = 1; /* back to one channel: panic on the old block first */
    assert(cb_output_globals(&settings) == CB_OK);
    assert(c_off[11][71] == 2 && c_cc123[11] == 2);
    sink.on(0, 3, 73, 100, 0);
    assert(c_on[10][73] == 1);
    settings.midi_out = 4;
    assert(cb_output_globals(&settings) == CB_INVALID);
    /* MATRIX: dest 0 = voices 1+2 on ch 3 (merge), dest 1 = voice 1 on ch 5 (fan-out),
     * dest 2 = all voices on ch 9; voice 3 (rank 2) only reaches ch 9. */
    for (uint32_t c = 0; c < 16; c++) {
        for (uint32_t k = 0; k < 128; k++) c_on[c][k] = c_off[c][k] = 0;
        c_cc123[c] = 0;
    }
    settings.midi_out = 1;
    assert(cb_output_globals(&settings) == CB_OK);
    cb_output_panic();
    settings.route[0] = (cb_route_t){2, 0x03};
    settings.route[1] = (cb_route_t){4, 0x01};
    settings.route[2] = (cb_route_t){8, 0xFF};
    settings.route[3].channel = 16;
    settings.midi_out = CB_MIDI_OUT_MATRIX;
    assert(cb_output_globals(&settings) == CB_INVALID); /* channel 16 is out of range */
    settings.route[3].channel = 0;
    assert(cb_output_globals(&settings) == CB_OK);
    for (uint32_t c = 0; c < 16; c++) c_cc123[c] = 0;
    sink.on(0, 5, 70, 100, 0); /* voice 0 */
    sink.on(0, 5, 71, 100, 0); /* voice 1 */
    sink.on(0, 5, 72, 100, 0); /* voice 2 */
    assert(c_on[2][70] == 1 && c_on[4][70] == 1 && c_on[8][70] == 1);
    assert(c_on[2][71] == 1 && !c_on[4][71] && c_on[8][71] == 1);
    assert(!c_on[2][72] && !c_on[4][72] && c_on[8][72] == 1);
    sink.on(0, 6, 71, 100, 0); /* same pitch, voice 1, another pad: shared claim per channel */
    assert(c_on[2][71] == 1 && c_on[8][71] == 1);
    sink.off(0, 5, 71);
    assert(!c_off[2][71] && !c_off[8][71]);
    sink.off(0, 6, 71);
    assert(c_off[2][71] == 1 && c_off[8][71] == 1);
    sink.on(0, 5, 70, 90, 1); /* retrigger hits every routed channel */
    assert(c_off[2][70] == 1 && c_off[4][70] == 1 && c_off[8][70] == 1 && c_on[8][70] == 2);
    settings.route[1].voices = 0x02; /* routing edit panics on the old routing first */
    assert(cb_output_globals(&settings) == CB_OK);
    assert(c_off[4][70] == 2 && c_off[8][72] == 1 && c_off[2][70] == 2);
    assert(c_cc123[2] == 1 && c_cc123[4] == 1 && c_cc123[8] == 1 && !c_cc123[0] && !c_cc123[1]);
    sink.on(0, 7, 72, 100, 0); /* nothing routes voice 2 except dest 2 */
    assert(c_on[8][72] == 2 && !c_on[4][72]);
    puts("ChordBoy output: shared claims, USB/TRS, no echo, sustain, retrigger, "
         "panic, PATCHBOY voice channels, MATRIX fan-out/merge PASS");
    return 0;
}
