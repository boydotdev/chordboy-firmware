/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "motion.h"
static int32_t cb_motion_limit(int32_t n, int32_t lo, int32_t hi)
{ return n < lo ? lo : n > hi ? hi : n; }
static uint8_t cb_motion_wrap(int32_t n, uint8_t count)
{ n %= count; return (uint8_t)(n < 0 ? n + count : n); }
void cb_motion_edit(cb_settings_t *s, uint8_t arp, uint8_t k, int16_t d)
{
    if (arp) {
        if (k == 0) s->arp.rate = (uint8_t)cb_motion_limit((int32_t)s->arp.rate + d, 0, 7);
        if (k == 1) s->arp.pattern = cb_motion_wrap((int32_t)s->arp.pattern + d, 6);
        if (k == 2) s->arp.gate_percent = (uint8_t)cb_motion_limit(s->arp.gate_percent + 5 * (int32_t)d, 1, 200);
        if (k == 3) s->arp.octaves = (uint8_t)cb_motion_limit(s->arp.octaves + (int32_t)d, 1, 3);
    } else {
        if (k == 0) s->strum.interval_ms = (uint16_t)cb_motion_limit(s->strum.interval_ms + 5 * (int32_t)d, 1, 1000);
        if (k == 1) s->strum.direction = (uint8_t)cb_motion_limit((int32_t)s->strum.direction + d, 0, 2);
        if (k == 2) s->strum.human_percent = (uint8_t)cb_motion_limit(s->strum.human_percent + 5 * (int32_t)d, 0, 100);
        if (k == 3) s->strum.let_ring = (uint8_t)cb_motion_limit(s->strum.let_ring + (int32_t)d, 0, 1);
    }
}
static uint32_t cb_motion_rand(cb_motion_t *m)
{
    uint32_t r = m->random;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    return m->random = r;
}
static const uint8_t cb_rate_num[8] = {1,2,1,1,1,1,1,1};
static const uint8_t cb_rate_den[8] = {1,3,2,3,4,6,8,12};
uint32_t cb_motion_interval(const cb_motion_t *m)
{
    uint32_t n = m->mode == CB_MODE_ARP ?
        m->beat * cb_rate_num[m->arp.rate] / cb_rate_den[m->arp.rate] :
        m->beat * (uint32_t)m->strum.interval_ms / 500u;
    return n ? n : 1;
}
static uint8_t cb_motion_due(uint32_t now, uint32_t at)
{ return now - at < UINT32_C(0x80000000); }
static void cb_motion_off(cb_motion_t *m, uint8_t p, uint8_t n)
{
    cb_motion_voice_t *v = &m->pad[p];
    uint8_t bit = (uint8_t)(1u << (n & 7));
    if (v->live[n >> 3] & bit) {
        v->live[n >> 3] &= (uint8_t)~bit;
        if (m->sink.off) m->sink.off(m->sink.context, (cb_owner_t)(p + 1), n);
    }
}
static void cb_motion_on(cb_motion_t *m, uint8_t p, uint8_t n, uint8_t retrigger)
{
    cb_motion_voice_t *v = &m->pad[p];
    v->live[n >> 3] |= (uint8_t)(1u << (n & 7));
    if (m->sink.on) m->sink.on(m->sink.context, (cb_owner_t)(p + 1), n, v->velocity, retrigger);
}
static void cb_motion_clear(cb_motion_t *m, uint8_t p)
{
    uint32_t n;
    for (n = 0; n < 128; n++) cb_motion_off(m, p, (uint8_t)n);
    m->pad[p].gate_mask = 0;
}
void cb_motion_init(cb_motion_t *m, const cb_note_sink_t *s)
{ *m = (cb_motion_t){.sink = *s, .random = UINT32_C(0x43424f59)}; }
void cb_motion_panic(cb_motion_t *m)
{
    uint8_t p;
    for (p = 0; p < CB_PAD_COUNT; p++) {
        cb_motion_clear(m, p);
        m->pad[p] = (cb_motion_voice_t){.count = 0};
    }
    m->alternate = 0;
}
static uint8_t cb_motion_contains(const cb_notes_t *c, uint8_t n)
{
    uint8_t i;
    for (i = 0; i < c->count; i++) if (c->note[i] == n) return 1;
    return 0;
}
static uint8_t cb_motion_same(const cb_notes_t *a, const cb_notes_t *b)
{
    uint8_t i;
    if (a->count != b->count) return 0;
    for (i = 0; i < a->count; i++) if (a->note[i] != b->note[i]) return 0;
    return 1;
}
static void cb_motion_expand(cb_motion_t *m, cb_motion_voice_t *v)
{
    uint8_t o, i, j, n, octaves = m->mode == CB_MODE_ARP ? m->arp.octaves : 1;
    v->count = 0;
    for (o = 0; o < octaves; o++) for (i = 0; i < v->chord.count; i++) {
        n = (uint8_t)cb_motion_limit(v->chord.note[i] + 12 * o, 0, 127);
        for (j = 0; j < v->count && v->notes[j] < n; j++) {}
        if (j < v->count && v->notes[j] == n) continue;
        { uint8_t k; for (k = v->count; k > j; k--) v->notes[k] = v->notes[k - 1]; }
        v->notes[j] = n; v->count++;
    }
}
static void cb_motion_expire(cb_motion_t *m, uint8_t p, uint32_t at)
{
    cb_motion_voice_t *v = &m->pad[p];
    uint8_t i;
    for (i = 0; i < v->count; i++) if ((v->gate_mask & (1u << i)) && cb_motion_due(at, v->gate[i])) {
        cb_motion_off(m, p, v->notes[i]); v->gate_mask &= ~(1u << i);
    }
}
static void cb_motion_fire(cb_motion_t *m, uint8_t p, uint32_t at)
{
    cb_motion_voice_t *v = &m->pad[p];
    uint32_t interval = cb_motion_interval(m), duration;
    uint8_t i = 0, first, last;
    if (!v->count) { v->started = 0; return; }
    if (m->mode == CB_MODE_ARP) {
        uint32_t k = v->step;
        uint8_t den = cb_rate_den[m->arp.rate];
        /* Carry sub-sample divisions so repeated triplet/binary steps stay on
         * the beat over long holds rather than drifting by truncation. */
        v->rate_rem = (uint8_t)(v->rate_rem + m->beat * cb_rate_num[m->arp.rate] % den);
        interval += v->rate_rem / den;
        v->rate_rem %= den;
        switch (m->arp.pattern) {
        case CB_ARP_DOWN: i = (uint8_t)(v->count - 1u - k % v->count); break;
        case CB_ARP_UP_DOWN:
            if (v->count > 1) { k %= 2u * (v->count - 1u); i = (uint8_t)(k < v->count ? k : 2u * (v->count - 1u) - k); }
            break;
        case CB_ARP_RANDOM: i = (uint8_t)(cb_motion_rand(m) % v->count); break;
        default: i = (uint8_t)(k % v->count); break;
        }
        first = m->arp.pattern == CB_ARP_CHORD ? 0 : i;
        last = m->arp.pattern == CB_ARP_CHORD ? v->count : (uint8_t)(i + 1);
        duration = interval * m->arp.gate_percent / 100u;
        if (!duration) duration = 1;
        for (i = first; i < last; i++) {
            cb_motion_on(m, p, v->notes[i], 1);
            v->gate[i] = at + duration;
            v->gate_mask |= 1u << i;
        }
    } else {
        i = (uint8_t)(v->reverse ? v->count - 1u - v->step : v->step);
        cb_motion_on(m, p, v->notes[i], 1);
        /* Timing only: each successive interval is within +/- human% of base,
         * at least one sample, so a finite sweep never changes pitch order. */
        if (m->strum.human_percent) {
            uint32_t span = interval * m->strum.human_percent / 100u;
            int32_t jitter = (int32_t)(cb_motion_rand(m) % (2u * span + 1u)) - (int32_t)span;
            interval = (uint32_t)cb_motion_limit((int32_t)interval + jitter, 1, INT32_MAX);
        }
    }
    v->step++;
    v->due = at + interval;
    if (m->mode == CB_MODE_STRUM && v->step >= v->count) v->started = 0;
}
static void cb_motion_start(cb_motion_t *m, uint8_t p)
{
    cb_motion_voice_t *v = &m->pad[p];
    cb_motion_clear(m, p);
    cb_motion_expand(m, v);
    v->step = 0; v->rate_rem = 0;
    v->started = m->running && (m->mode == CB_MODE_ARP || m->mode == CB_MODE_STRUM);
    if (v->started) {
        if (m->mode == CB_MODE_STRUM) {
            v->reverse = m->strum.direction == CB_STRUM_DOWN ||
                (m->strum.direction == CB_STRUM_ALTERNATE && m->alternate);
            if (m->strum.direction == CB_STRUM_ALTERNATE) m->alternate ^= 1u;
        }
        cb_motion_fire(m, p, m->now);
    }
}
void cb_motion_sync(cb_motion_t *m, const cb_core_t *c, const cb_settings_t *s, uint32_t beat, uint8_t running)
{
    uint8_t p, changed = m->mode != s->mode ||
        m->arp.rate != s->arp.rate || m->arp.pattern != s->arp.pattern ||
        m->arp.gate_percent != s->arp.gate_percent || m->arp.octaves != s->arp.octaves ||
        m->strum.interval_ms != s->strum.interval_ms || m->strum.direction != s->strum.direction ||
        m->strum.human_percent != s->strum.human_percent || m->strum.let_ring != s->strum.let_ring;
    uint32_t oldbeat = m->beat;
    if (running && !m->running) changed = 1;
    m->mode = s->mode; m->arp = s->arp; m->strum = s->strum;
    m->beat = beat ? beat : 22050u; m->running = running;
    for (p = 0; p < CB_PAD_COUNT; p++) {
        cb_motion_voice_t *v = &m->pad[p];
        uint8_t held = !!(c->held & (1u << p)), fresh = held && !v->held;
        uint8_t shape = !cb_motion_same(&v->chord, &c->owned[p]);
        uint8_t i;
        if (!held) {
            if (v->held) { cb_motion_clear(m, p); *v = (cb_motion_voice_t){.count = 0}; }
            continue;
        }
        v->held = 1; v->velocity = c->velocity[p];
        if (shape || fresh) { v->chord = c->owned[p]; v->wheel = -2; }
        if (v->manual) continue; /* Only physical release re-enables automation. */
        if (m->mode == CB_MODE_OFF) {
            if (!fresh && !shape && !changed) continue;
            /* Preserve common tones and every other pad's claims during edits. */
            for (i = 0; i < 128; i++) if (!cb_motion_contains(&v->chord, i)) cb_motion_off(m, p, i);
            for (i = 0; i < v->chord.count; i++) cb_motion_on(m, p, v->chord.note[i], 0);
            v->started = 0;
            v->gate_mask = 0;
        } else if (fresh || shape || changed) {
            cb_motion_start(m, p);
        } else if (oldbeat && oldbeat != m->beat) {
            /* Tempo changes preserve fractional progress, including pending gates. */
            if (v->started) v->due = m->now + (uint32_t)((uint64_t)(v->due - m->now) * m->beat / oldbeat);
            for (i = 0; i < v->count; i++) if (v->gate_mask & (1u << i))
                v->gate[i] = m->now + (uint32_t)((uint64_t)(v->gate[i] - m->now) * m->beat / oldbeat);
        }
    }
}
void cb_motion_advance(cb_motion_t *m, uint32_t frames)
{
    uint8_t p;
    if (!m->running) return;
    m->now += frames;
    for (p = 0; p < CB_PAD_COUNT; p++) {
        cb_motion_voice_t *v = &m->pad[p];
        uint8_t work = 0;
        if (!v->held || v->manual) continue;
        while (v->started && cb_motion_due(m->now, v->due) && work++ < 64) {
            uint32_t at = v->due;
            cb_motion_expire(m, p, at);
            cb_motion_fire(m, p, at);
        }
        /* Bounded catch-up even for a malformed host-sized block. Device blocks
         * are <=128 frames; external interpolation is bounded by Felucca. */
        if (v->started && cb_motion_due(m->now, v->due)) v->due = m->now + cb_motion_interval(m);
        cb_motion_expire(m, p, m->now);
    }
}
uint8_t cb_motion_target(const cb_core_t *c, uint32_t physical)
{
    uint8_t p, target = CB_NO_PAD;
    for (p = 0; p < CB_PAD_COUNT; p++) if (physical & c->held & (1u << p))
        if (target == CB_NO_PAD || c->press_serial[p] < c->press_serial[target]) target = p;
    return target;
}
uint8_t cb_motion_voice(void *ctx, cb_owner_t owner, uint8_t n)
{
    const cb_motion_voice_t *v;
    uint8_t i, o, below = 0;
    if (!ctx || owner < 1 || owner > CB_PAD_COUNT) return 0;
    v = &((const cb_motion_t *)ctx)->pad[owner - 1];
    for (o = 0; o < 3; o++) for (i = 0; i < v->chord.count; i++)
        if (v->chord.note[i] + 12 * o == n) return i;
    /* Clamped octave copy or unknown note: rank by pitch among chord tones. */
    for (i = 0; i < v->chord.count; i++) if (v->chord.note[i] < n) below++;
    return below && below >= v->chord.count ? (uint8_t)(v->chord.count - 1u) : below;
}
void cb_motion_wheel(cb_motion_t *m, uint8_t p, int16_t delta)
{
    cb_motion_voice_t *v;
    int32_t steps = delta, direction = delta < 0 ? -1 : 1;
    if (p >= CB_PAD_COUNT || !delta) return;
    v = &m->pad[p];
    if (!v->held || !v->chord.count) return;
    if (!v->manual) {
        cb_motion_clear(m, p); v->manual = 1; v->started = 0;
    }
    /* At most n strings + gaps + the edge stop. Extra outward detents have no
     * effect, including INT16_MIN. Repeated note crossings explicitly retrigger. */
    if (steps < 0) steps = -steps;
    if (steps > (int32_t)(2 * CB_MAX_NOTES + 2)) steps = 2 * CB_MAX_NOTES + 2;
    while (steps--) {
        if (v->wheel == -2) v->wheel = direction > 0 ? 0 : (int8_t)(2 * (v->chord.count - 1));
        else {
            int32_t next = v->wheel + direction;
            next = cb_motion_limit(next, -1, 2 * v->chord.count - 1);
            if (next == v->wheel) break;
            v->wheel = (int8_t)next;
        }
        if (v->wheel >= 0 && !(v->wheel & 1) && v->wheel < 2 * v->chord.count) {
            cb_motion_on(m, p, v->chord.note[(uint8_t)v->wheel / 2], 1);
            v->gate_mask = 0;
        }
    }
}
