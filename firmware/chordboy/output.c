/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "output.h"
#include "platform.h"
/* Pad and raw input claims survive local voice stealing. No heap, no eviction.
 */
static uint8_t cb_pad_claim[CB_PAD_COUNT][16], cb_raw_claim[2][16][16], cb_raw_down[2][16][16];
static uint8_t cb_local_count[128], cb_send_count[16][128], cb_sustain[2][16];
/* PATCHBOY: send voice of each pad/pitch claim, two 3-bit voices per byte. */
static uint8_t cb_pad_voice[CB_PAD_COUNT][64];
static uint8_t cb_out_enabled = 1, cb_out_mode = 1, cb_out_channel, cb_in_channel = 16;
static cb_route_t cb_out_route[CB_ROUTE_COUNT];
static cb_voice_fn cb_voice_of;
static void *cb_voice_ctx;
void cb_output_voice_source(cb_voice_fn fn, void *context)
{
    cb_voice_of = fn;
    cb_voice_ctx = context;
}
/* Channels (bit c = channel c) a voice sends on in the current mode. */
static uint16_t cb_voice_channels(uint8_t voice)
{
    uint16_t m = 0;
    uint32_t d;
    if (cb_out_mode == CB_MIDI_OUT_PATCHBOY)
        return (uint16_t)(1u << ((cb_out_channel + voice) & 15u));
    if (cb_out_mode != CB_MIDI_OUT_MATRIX)
        return (uint16_t)(1u << cb_out_channel);
    for (d = 0; d < CB_ROUTE_COUNT; d++)
        if (cb_out_route[d].voices & (1u << voice))
            m |= (uint16_t)(1u << (cb_out_route[d].channel & 15u));
    return m;
}
static uint16_t cb_channels_used(void)
{
    uint16_t m = 0;
    uint8_t v;
    for (v = 0; v < CB_MAX_NOTES; v++)
        m |= cb_voice_channels(v);
    return m;
}
static void cb_send_on(uint8_t voice, uint8_t n, uint8_t v)
{
    uint16_t m = cb_voice_channels(voice);
    uint8_t c;
    for (c = 0; c < 16; c++)
        if ((m >> c) & 1u && !cb_send_count[c][n]++ && cb_out_enabled)
            cb_platform_midi((uint8_t)(0x90 | c), n, v);
}
static void cb_send_off(uint8_t voice, uint8_t n)
{
    uint16_t m = cb_voice_channels(voice);
    uint8_t c;
    for (c = 0; c < 16; c++)
        if ((m >> c) & 1u && cb_send_count[c][n] && !--cb_send_count[c][n] && cb_out_enabled)
            cb_platform_midi((uint8_t)(0x80 | c), n, 0);
}
static uint8_t cb_stored_voice(cb_owner_t owner, uint8_t n)
{
    return (uint8_t)((cb_pad_voice[owner - 1][n >> 1] >> ((n & 1u) * 4u)) & 7u);
}
static uint8_t cb_new_voice(cb_owner_t owner, uint8_t n)
{
    uint8_t voice = 0, shift = (uint8_t)((n & 1u) * 4u), *slot = &cb_pad_voice[owner - 1][n >> 1];
    if ((cb_out_mode == CB_MIDI_OUT_PATCHBOY || cb_out_mode == CB_MIDI_OUT_MATRIX) && cb_voice_of) {
        voice = cb_voice_of(cb_voice_ctx, owner, n);
        if (voice >= CB_MAX_NOTES)
            voice = CB_MAX_NOTES - 1u;
    }
    *slot = (uint8_t)((*slot & ~(15u << shift)) | ((unsigned)voice << shift));
    return voice;
}
static uint8_t *cb_claim(cb_owner_t owner, uint8_t note, uint8_t *send)
{
    uint32_t v;
    *send = owner >= 1 && owner <= CB_PAD_COUNT;
    if (*send)
        return &cb_pad_claim[owner - 1][note >> 3];
    if (owner < 0x100 || owner >= 0x1100)
        return 0;
    v = owner - 0x100;
    return &cb_raw_claim[v / 2048][(v % 2048) / 128][note >> 3];
}
static void cb_on(void *ctx, cb_owner_t owner, uint8_t n, uint8_t v, uint8_t retrigger)
{
    uint8_t send, *p, bit, voice;
    (void)ctx;
    if (n > 127 || !v || v > 127)
        return;
    p = cb_claim(owner, n, &send);
    if (!p)
        return;
    bit = (uint8_t)(1u << (n & 7));
    if (*p & bit) {
        if (retrigger) {
            cb_platform_note(0, n, 0);
            cb_platform_note(1, n, v);
            if (send && cb_out_enabled) {
                uint16_t m;
                uint8_t c;
                voice = cb_stored_voice(owner, n);
                m = cb_voice_channels(voice);
                for (c = 0; c < 16; c++)
                    if ((m >> c) & 1u) {
                        cb_platform_midi((uint8_t)(0x80 | c), n, 0);
                        cb_platform_midi((uint8_t)(0x90 | c), n, v);
                    }
            }
        }
        return;
    }
    *p |= bit;
    if (!cb_local_count[n]++)
        cb_platform_note(1, n, v);
    if (send) {
        voice = cb_new_voice(owner, n);
        cb_send_on(voice, n, v);
    }
}
static void cb_off(void *ctx, cb_owner_t owner, uint8_t n)
{
    uint8_t send, *p, bit, voice;
    (void)ctx;
    if (n > 127)
        return;
    p = cb_claim(owner, n, &send);
    if (!p)
        return;
    bit = (uint8_t)(1u << (n & 7));
    if (!(*p & bit))
        return;
    *p &= (uint8_t)~bit;
    if (cb_local_count[n] && !--cb_local_count[n])
        cb_platform_note(0, n, 0);
    if (send) {
        voice = cb_stored_voice(owner, n);
        cb_send_off(voice, n);
    }
}
cb_note_sink_t cb_output_sink(void)
{
    cb_note_sink_t s = {0, cb_on, cb_off};
    return s;
}
void cb_output_panic(void)
{
    uint32_t i, s, c, n;
    cb_platform_silence(); /* Clear stale queued traffic BEFORE emitting cleanup. */
    for (c = 0; c < 16; c++)
        for (i = 0; i < 128; i++) {
            if (cb_send_count[c][i] && cb_out_enabled)
                cb_platform_midi((uint8_t)(0x80 | c), (uint8_t)i, 0);
            cb_send_count[c][i] = 0;
        }
    for (i = 0; i < 128; i++)
        cb_local_count[i] = 0;
    for (i = 0; i < CB_PAD_COUNT; i++)
        for (n = 0; n < 16; n++)
            cb_pad_claim[i][n] = 0;
    for (s = 0; s < 2; s++)
        for (c = 0; c < 16; c++) {
            cb_sustain[s][c] = 0;
            for (n = 0; n < 16; n++)
                cb_raw_claim[s][c][n] = cb_raw_down[s][c][n] = 0;
        }
    if (cb_out_enabled) {
        uint16_t used = cb_channels_used();
        for (c = 0; c < 16; c++)
            if ((used >> c) & 1u) {
                cb_platform_midi((uint8_t)(0xB0 | c), 64, 0);
                cb_platform_midi((uint8_t)(0xB0 | c), 123, 0);
                cb_platform_midi((uint8_t)(0xB0 | c), 120, 0);
            }
    }
}
cb_result_t cb_output_sound(const cb_sound_t *s)
{
    if (!s)
        return CB_INVALID;
    if (!s->live_fx) cb_output_panic();
    return cb_platform_sound(s);
}
cb_result_t cb_output_globals(const cb_settings_t *s)
{
    uint32_t d;
    uint8_t route_changed = 0;
    cb_result_t result;
    if (!s || s->midi_channel > 15 || s->midi_in_channel > 16 || s->midi_out > CB_MIDI_OUT_MATRIX)
        return CB_INVALID;
    for (d = 0; d < CB_ROUTE_COUNT; d++) {
        if (s->route[d].channel > 15)
            return CB_INVALID;
        route_changed |= (uint8_t)(cb_out_route[d].channel != s->route[d].channel ||
                                   cb_out_route[d].voices != s->route[d].voices);
    }
    result = cb_platform_globals(s);
    if (result != CB_OK)
        return result;
    if (cb_out_channel != s->midi_channel || cb_out_mode != s->midi_out ||
        cb_in_channel != s->midi_in_channel || route_changed)
        cb_output_panic();
    for (d = 0; d < CB_ROUTE_COUNT; d++)
        cb_out_route[d] = s->route[d];
    cb_out_channel = s->midi_channel;
    cb_out_mode = s->midi_out;
    cb_out_enabled = !!s->midi_out;
    cb_in_channel = s->midi_in_channel;
    return CB_OK;
}
void cb_output_midi(uint8_t source, uint8_t st, uint8_t a, uint8_t b)
{
    uint32_t ch = st & 15u, s = source == 2u ? 1u : 0u, n;
    uint8_t bit;
    cb_owner_t owner;
    if ((source != 1 && source != 2) || st < 0x80 || st >= 0xF0 || a > 127 || b > 127 ||
        (cb_in_channel < 16 && ch != cb_in_channel))
        return;
    owner = (cb_owner_t)(0x100 + s * 2048 + ch * 128 + a);
    bit = (uint8_t)(1u << (a & 7));
    if ((st & 0xF0) == 0x90 && b) {
        cb_raw_down[s][ch][a >> 3] |= bit;
        cb_on(0, owner, a, b, 0);
    } else if ((st & 0xF0) == 0x80 || ((st & 0xF0) == 0x90 && !b)) {
        cb_raw_down[s][ch][a >> 3] &= (uint8_t)~bit;
        if (!cb_sustain[s][ch])
            cb_off(0, owner, a);
    } else if ((st & 0xF0) == 0xB0) {
        if (a == 64) {
            cb_sustain[s][ch] = b >= 64;
            if (b < 64)
                for (n = 0; n < 128; n++)
                    if (!(cb_raw_down[s][ch][n >> 3] & (1u << (n & 7))))
                        cb_off(0, (cb_owner_t)(0x100 + s * 2048 + ch * 128 + n), (uint8_t)n);
        } else if (a == 120 || a == 123) {
            for (n = 0; n < 128; n++)
                cb_off(0, (cb_owner_t)(0x100 + s * 2048 + ch * 128 + n), (uint8_t)n);
            for (n = 0; n < 16; n++)
                cb_raw_down[s][ch][n] = 0;
            cb_sustain[s][ch] = 0;
        } else
            cb_platform_cc(a, b);
    } else if ((st & 0xF0) == 0xE0)
        cb_platform_bend((int16_t)(((int)b * 128 + a) - 8192));
    else if ((st & 0xF0) == 0xD0)
        cb_platform_cc(128, a);
}

void cb_output_pitches(uint8_t bits[16])
{
    uint32_t n;
    for (n = 0; n < 16; n++) bits[n] = 0;
    for (n = 0; n < 128; n++)
        if (cb_local_count[n]) bits[n >> 3] |= (uint8_t)(1u << (n & 7));
}
