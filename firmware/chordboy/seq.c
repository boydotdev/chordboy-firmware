/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Chord-step sequencer model, store codec and transport. Uses persistence.c's
 * record helpers (include it first). No allocation; every loop is bounded. */
#include "seq.h"
void cb_seq_clear(cb_seq_t *s)
{
    uint32_t i;
    s->length = CB_SEQ_DEFAULT_LENGTH;
    s->rate = CB_SEQ_RATE_16;
    for (i = 0; i < CB_SEQ_STEPS; i++) s->step[i] = CB_SEQ_REST;
}
cb_result_t cb_seq_validate(const cb_seq_t *s)
{
    uint32_t i;
    if (!s || !s->length || s->length > CB_SEQ_STEPS || s->rate >= CB_SEQ_RATE_COUNT) return CB_INVALID;
    for (i = 0; i < CB_SEQ_STEPS; i++)
        if (s->step[i] >= CB_PAD_COUNT && s->step[i] != CB_SEQ_REST && s->step[i] != CB_SEQ_TIE) return CB_INVALID;
    return CB_OK;
}
uint8_t cb_seq_empty(const cb_seq_t *s)
{
    uint32_t i;
    for (i = 0; i < s->length; i++) if (s->step[i] < CB_PAD_COUNT) return 0;
    return 1;
}
cb_result_t cb_seq_store_encode(const cb_seq_t *r, uint8_t *p, uint32_t n)
{
    uint32_t i;
    if (!r || !p || n < CB_SEQ_STORE_SIZE) return CB_INVALID;
    for (i = 0; i < CB_SEQ_RECORDS; i++) if (cb_seq_validate(&r[i]) != CB_OK) return CB_INVALID;
    cb_record_zero(p, CB_SEQ_STORE_SIZE);
    cb_record_copy(p, "CBSQ", 4); p[4] = 1; cb_put16(p + 6, CB_SEQ_STORE_SIZE);
    for (i = 0; i < CB_SEQ_RECORDS; i++) {
        uint8_t *q = p + 8 + i * CB_SEQ_RECORD_SIZE;
        q[0] = r[i].length; q[1] = r[i].rate;
        cb_record_copy(q + 2, r[i].step, CB_SEQ_STEPS);
    }
    cb_put32(p + CB_SEQ_STORE_SIZE - 4, cb_record_crc(p, CB_SEQ_STORE_SIZE - 4));
    return CB_OK;
}
cb_result_t cb_seq_store_decode(cb_seq_t *out, const uint8_t *p, uint32_t n)
{
    uint32_t i, k;
    if (!out || !p || n != CB_SEQ_STORE_SIZE || cb_record_diff(p, "CBSQ", 4) || p[4] != 1 || p[5] ||
        cb_get16(p + 6) != n || cb_get32(p + n - 4) != cb_record_crc(p, n - 4)) return CB_INVALID;
    /* Validate every record in place before replacing anything. */
    for (i = 0; i < CB_SEQ_RECORDS; i++) {
        const uint8_t *q = p + 8 + i * CB_SEQ_RECORD_SIZE;
        if (!q[0] || q[0] > CB_SEQ_STEPS || q[1] >= CB_SEQ_RATE_COUNT) return CB_INVALID;
        for (k = 0; k < CB_SEQ_STEPS; k++)
            if (q[2 + k] >= CB_PAD_COUNT && q[2 + k] != CB_SEQ_REST && q[2 + k] != CB_SEQ_TIE) return CB_INVALID;
    }
    for (i = 0; i < CB_SEQ_RECORDS; i++) {
        const uint8_t *q = p + 8 + i * CB_SEQ_RECORD_SIZE;
        out[i].length = q[0]; out[i].rate = q[1];
        cb_record_copy(out[i].step, q + 2, CB_SEQ_STEPS);
    }
    return CB_OK;
}
void cb_seq_player_init(cb_seq_player_t *p)
{
    *p = (cb_seq_player_t){0};
    p->sounding = p->rec_pad = CB_NO_PAD;
}
static void cb_seq_let_go(cb_seq_player_t *p, const cb_seq_sink_t *k)
{
    uint8_t old = p->sounding;
    p->sounding = CB_NO_PAD;
    if (old != CB_NO_PAD && k->release) k->release(k->context, old);
}
static void cb_seq_fire(cb_seq_player_t *p, const cb_seq_t *s, const cb_seq_sink_t *k)
{
    uint8_t v = s->step[p->pos];
    if (v == CB_SEQ_TIE) return; /* keep the previous chord */
    cb_seq_let_go(p, k);         /* a repeated key retriggers */
    if (v < CB_PAD_COUNT) {
        p->sounding = v;
        if (k->press) k->press(k->context, v);
    }
}
void cb_seq_start(cb_seq_player_t *p, const cb_seq_t *s, const cb_seq_sink_t *k)
{
    if (cb_seq_validate(s) != CB_OK) return;
    cb_seq_let_go(p, k);
    p->playing = 1; p->pos = 0; p->phase = 0;
    p->rec_pad = CB_NO_PAD;
    cb_seq_fire(p, s, k);
}
void cb_seq_stop(cb_seq_player_t *p, const cb_seq_sink_t *k)
{
    p->playing = 0; p->phase = 0; p->rec_pad = CB_NO_PAD;
    cb_seq_let_go(p, k);
}
void cb_seq_advance(cb_seq_player_t *p, cb_seq_t *s, const cb_seq_sink_t *k, uint32_t frames, uint32_t beat)
{
    uint32_t guard = 0;
    if (!p->playing || !frames || !beat || cb_seq_validate(s) != CB_OK) return;
    if (p->pos >= s->length) p->pos = 0; /* length shortened while playing */
    p->phase += frames << s->rate;       /* 1, 2 or 4 steps per beat */
    while (p->phase >= beat && guard++ < CB_SEQ_STEPS) {
        p->phase -= beat;
        p->pos = (uint8_t)((p->pos + 1u) % s->length);
        if (p->rec_pad != CB_NO_PAD && p->pos != p->rec_step) s->step[p->pos] = CB_SEQ_TIE;
        cb_seq_fire(p, s, k);
    }
    if (p->phase >= beat) p->phase %= beat; /* bounded catch-up for a malformed block */
}
uint8_t cb_seq_record(cb_seq_player_t *p, cb_seq_t *s, const cb_seq_sink_t *k, uint8_t pad, uint32_t beat)
{
    uint8_t at;
    if (pad >= CB_PAD_COUNT || cb_seq_validate(s) != CB_OK) return CB_NO_PAD;
    if (p->pos >= s->length) p->pos = 0;
    if (!p->playing || !beat || (uint64_t)p->phase * 2u < beat) {
        at = p->pos;
        if (p->playing && p->sounding != pad) cb_seq_let_go(p, k); /* this step's chord is now `pad` */
        if (p->playing) p->sounding = pad;
    } else at = (uint8_t)((p->pos + 1u) % s->length); /* fires at the next boundary */
    s->step[at] = pad;
    p->rec_pad = pad; p->rec_step = at;
    return at;
}
void cb_seq_record_release(cb_seq_player_t *p, uint8_t pad)
{
    if (p->rec_pad == pad) p->rec_pad = CB_NO_PAD;
}
void cb_seq_forget(cb_seq_player_t *p)
{
    p->sounding = CB_NO_PAD;
    p->rec_pad = CB_NO_PAD;
}
