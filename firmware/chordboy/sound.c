/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Felucca track_t stays private: only part 0 is playable. */
static const uint8_t CB_ENGINES[] = {0, 2, 3, ENGI_SAMPLE, 5, 6, 7, 8, ENGI_PHYS, ENGI_FM6};
static uint8_t cb_engine_index;
static char cb_source_name[13];
static uint8_t cb_discard_confirm;
static uint8_t cb_user_slot, cb_patch_confirm;
static volatile uint8_t cb_patch_pending, cb_patch_done;
static void cb_fx_restored(const cb_sound_t *s);
static void cb_fx_loaded(void);
static uint8_t cb_patch_browse(int16_t delta);
static void cb_patch_name(char *name);
static void cb_fx_capture(cb_settings_t *s);
static void cb_fx_live(const cb_sound_t *s);
static void cb_fx_global_live(const cb_settings_t *s);
static void cb_fx_globals_restored(const cb_settings_t *s);
static uint8_t cb_fx_global_edit;
static volatile uint32_t cb_audio_revision;
uint32_t cb_platform_audio_revision(void) { return cb_audio_revision; }
/* Prefer factory polyphonic pads/keys/plucks; no stock mono bass/lead patches.
 */
static uint8_t cb_pending_note[128], cb_have_pending;
static uint8_t cb_preset_step(uint8_t engine, uint8_t preset, int32_t delta)
{
    const engine_t *e = ENGINES[engine];
    uint8_t choices[256];
    uint32_t i, count = 0;
    int32_t selected = -1;
    for (i = 0; i < e->npresets; i++)
        if (!e->presets[i].mono) {
            if (i == preset)
                selected = (int32_t)count;
            choices[count++] = (uint8_t)i;
        }
    if (!count)
        return 0;
    if (selected < 0)
        selected = delta < 0 ? 0 : -1;
    selected = (selected + delta) % (int32_t)count;
    if (selected < 0)
        selected += (int32_t)count;
    return choices[selected];
}
void cb_platform_note(uint8_t on, uint8_t n, uint8_t v)
{
    track_t *t = &trk[0];
    cb_audio_revision++;
    if (!on) {
        cb_pending_note[n] = 0;
        trk_note_off(t, n);
    } else if (t->xf_on || t->eng_req != t->engine) {
        cb_pending_note[n] = v;
        cb_have_pending = 1;
    } else
        trk_note_on(t, n, v);
}
/* Felucca's crossfade queues four notes internally. ChordBoy can own eight;
 * defer through this complete pitch set so a fade cannot truncate a chord. */
static void cb_sound_pending(void)
{
    uint32_t i;
    if (!cb_have_pending || trk[0].xf_on || trk[0].eng_req != trk[0].engine)
        return;
    cb_have_pending = 0;
    for (i = 0; i < 128; i++)
        if (cb_pending_note[i]) {
            uint8_t v = cb_pending_note[i];
            cb_pending_note[i] = 0;
            trk_note_on(&trk[0], i, v);
        }
}
/* The USB platform ring is 64 packets. A multi-pad burst/panic can exceed it.
 * This bounded app spool holds every pitch plus cleanup and drains each block.
 * A host may configure USB without reading MIDI. Never let that stop local
 * voices: omit clocks behind a backlog, and recover lost musical output with
 * downstream cleanup only. Input loss still uses the input layer's panic. */
#define CB_MIDI_QUEUE 256u
static uint32_t cb_midi_queue[CB_MIDI_QUEUE], cb_midi_w, cb_midi_r;
void cb_platform_midi(uint8_t s, uint8_t a, uint8_t b)
{
    uint32_t cin = s >= 0xF8 ? 15u : s >> 4;
    if (!usb.config)
        return;
    /* A delayed clock is no longer useful. In particular, do not fill the
     * spool with clocks while no host application is reading the endpoint. */
    if (s == 0xF8 && (cb_midi_w != cb_midi_r || mo_w - mo_r >= MQ))
        return;
    if (cb_midi_w - cb_midi_r >= CB_MIDI_QUEUE) {
        uint32_t channel;
        /* The audio/control context owns both writers; the USB reader cannot
         * interleave here. An already submitted packet may still arrive, so
         * follow it with cleanup on every channel (including former output
         * channels), then resume new events. Do not replay stale attacks or
         * clear local pad/raw-note claims, schedules, or input events. */
        mo_w = mo_r;
        cb_midi_r = cb_midi_w;
        for (channel = 0; channel < 16; channel++) {
            uint32_t status = (0xB0u | channel) << 8;
            cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] = 11u | status | (64u << 16);
            cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] = 11u | status | (123u << 16);
            cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] = 11u | status | (120u << 16);
        }
    }
    cb_midi_queue[cb_midi_w++ % CB_MIDI_QUEUE] =
        cin | ((uint32_t)s << 8) | ((uint32_t)a << 16) | ((uint32_t)b << 24);
}
static void cb_midi_drain(void)
{
    if (!usb.config) {
        cb_midi_r = cb_midi_w;
        return;
    }
    while (cb_midi_r != cb_midi_w && mo_w - mo_r < MQ)
        midi_out_event(cb_midi_queue[cb_midi_r++ % CB_MIDI_QUEUE]);
}
void cb_platform_silence(void)
{
    uint32_t i;
    for (i = 0; i < NPART; i++) {
        trk_all_off(&trk[i]);
        trk[i].nmono = 0;
    }
    midi_bend_target[0] = 0;
    memset(cb_pending_note, 0, sizeof cb_pending_note);
    cb_have_pending = 0;
    mo_w = mo_r;
    cb_midi_r = cb_midi_w;
}
void cb_platform_bend(int16_t v) { midi_bend_target[0] = (int32_t)v * 512 / 8192; }
void cb_platform_cc(uint8_t c, uint8_t v)
{
    if (c == 128)
        mod_midi(&trk[0], 0xD0, v, 0);
    else
        mod_midi(&trk[0], 0xB0, c, v);
}
uint32_t cb_platform_lock(void) { return irq_save(); }
void cb_platform_unlock(uint32_t f) { irq_restore(f); }
static void cb_factory(uint8_t engine, uint8_t preset)
{
    track_t *t = &trk[0];
    const engine_t *e = ENGINES[engine];
    uint32_t i;
    /* Reuse Felucca's bounded four-block fade, including same-engine loads. */
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active) {
            t->xf_on = 1;
            t->xf = XF_BLOCKS;
            break;
        }
    t->eng_req = engine;
    t->preset = e->npresets ? preset % e->npresets : 0;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = i < P_E0 ? TP[i].def : e->edit[i - P_E0].def;
    if (e->npresets) {
        const preset_t *p = &e->presets[t->preset];
        static const uint8_t sends[] = {0, 24, 28, 36};
        for (i = 0; i < 8; i++)
            t->p[P_E0 + i] = p->e[i];
        for (i = 0; i < 4; i++) {
            t->p[P_ATK + i] = p->env[i];
            t->p[P_DIST + i] = p->fx[i] ? p->fx[i] - 1 : sends[i];
        }
        t->p[P_ED_FLT] = p->fenv;
    }
    t->p[P_VOICE] = V_POLY;
    t->p[P_AMODE] = 0;
    t->p[P_CHRD] = 0;
    fm6_track_loaded(t);
    engine_block(t);
    cb_fx_loaded();
}
static cb_result_t cb_sound_validate(const cb_sound_t *s)
{
    uint32_t i;
    if (s->engine >= NENGINES || s->engine == ENGI_DIGITAL || s->param_count > P_COUNT)
        return CB_INVALID;
    for (i = 0; i < s->param_count; i++) {
        const param_desc_t *d = i < P_E0 ? &TP[i] : &ENGINES[s->engine]->edit[i - P_E0];
        if (s->param[i] < d->min || s->param[i] > d->max)
            return CB_INVALID;
    }
    if(s->fx_origin_valid) {
        static const uint8_t ids[]={P_ITYPE,P_IA,P_IB,P_IC,P_IMIX,P_DIST,P_CHOR,P_DLY,P_REV};
        if(s->user_slot>32) return CB_INVALID;
        for(i=0;i<9;i++) if(s->fx_original[i]<TP[ids[i]].min || s->fx_original[i]>TP[ids[i]].max) return CB_INVALID;
    }
    if (ENGINES[s->engine]->npresets ? s->preset>=ENGINES[s->engine]->npresets : s->preset!=0)
        return CB_INVALID;
    return CB_OK;
}
cb_result_t cb_platform_sound(const cb_sound_t *s)
{
    uint32_t i;
    if(cb_sound_validate(s)!=CB_OK) return CB_INVALID;
    if (s->live_fx) { cb_fx_live(s); return CB_OK; }
    cb_factory(s->engine, s->preset);
    for(i=0;i<sizeof CB_ENGINES;i++)
        if(CB_ENGINES[i]==s->engine) { cb_engine_index=(uint8_t)i; break; }
    for (i = 0; i < s->param_count; i++)
        trk[0].p[i] = s->param[i];
    trk[0].p[P_AMODE] = 0;
    trk[0].p[P_CHRD] = 0;
    fm6_track_loaded(&trk[0]);
    cb_fx_restored(s);
    return CB_OK;
}
static cb_result_t cb_globals_validate(const cb_settings_t *s)
{
    uint32_t i;
    if (s->global_count > CB_GLOBAL_PARAM_CAP || s->global_count > G_COUNT || s->clock_source > 2)
        return CB_INVALID;
    for (i = 0; i < s->global_count; i++)
        if (s->global[i] < GP[i].min || s->global[i] > GP[i].max)
            return CB_INVALID;
    return CB_OK;
}
cb_result_t cb_platform_validate_settings(const cb_settings_t *s)
{
    return cb_sound_validate(&s->sound)==CB_OK && cb_globals_validate(s)==CB_OK ? CB_OK : CB_INVALID;
}
cb_result_t cb_platform_globals(const cb_settings_t *s)
{
    uint32_t i;
    if(cb_globals_validate(s)!=CB_OK) return CB_INVALID;
    if (cb_fx_global_edit) { cb_fx_global_live(s); return CB_OK; }
    for (i = 0; i < s->global_count; i++)
        song.g[i] = s->global[i];
    song.g[G_BPM] = (int16_t)clamp(s->bpm, 40, 240);
    song.g[G_CLOCK] = s->clock_source;
    cb_fx_globals_restored(s);
    return CB_OK;
}
void cb_platform_browse(int16_t d, uint8_t engine)
{
    uint32_t n = sizeof CB_ENGINES;
    int32_t p;
    if (engine) {
        p = (int32_t)cb_engine_index + d;
        cb_engine_index = (uint8_t)((p % (int32_t)n + (int32_t)n) % (int32_t)n);
        cb_factory(CB_ENGINES[cb_engine_index], cb_preset_step(CB_ENGINES[cb_engine_index], 255, 1));
    } else if (!cb_patch_browse(d))
        cb_factory(trk[0].eng_req, cb_preset_step(trk[0].eng_req, trk[0].preset, d));
}
void cb_platform_names(char *engine, char *preset)
{
    const engine_t *e = ENGINES[trk[0].eng_req];
    cb_text_copy(engine, e->name, 20);
    cb_patch_name(preset);
    if (preset[0]) return;
    cb_text_copy(preset, e->npresets ? e->presets[trk[0].preset % e->npresets].name : "INIT", 24);
}
static void cb_sound_init(void)
{
    uint32_t i, j;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (i = 0; i < NPART; i++) {
        for (j = 0; j < P_E0; j++)
            trk[i].p[j] = TP[j].def;
        trk[i].p[P_MUTE] = i != 0;
    }
    fm6_init();
    cb_factory(0, 1);
    song.master_q12 = 2048;
}

static volatile uint8_t cb_audio_nonzero;
static void cb_audio_observe(const int32_t *out, uint32_t n)
{
    uint32_t i; uint8_t active=0;
    for(i=0;i<2*n;i++) if(out[i]>4 || out[i]<-4) { active=1; break; }
    cb_audio_nonzero=active;
    if(active) cb_audio_revision++;
}
#define FELUCCA_AUDIO_OBSERVE(out,n) cb_audio_observe(out,n)
uint8_t cb_platform_quiet(void)
{
    uint32_t f = irq_save(), i;
    uint8_t quiet = !song.playing && !cb_audio_nonzero;
#if FELUCCA_UAC
    if(uac.alt) quiet=0; /* Never interrupt an active USB recording stream. */
#endif
    for (i = 0; i < 128; i++)
        if (cb_local_count[i] || cb_pending_note[i]) {
            quiet = 0;
            break;
        }
    for (i = 0; i < NVOICE; i++)
        if (trk[0].v[i].active) {
            quiet = 0;
            break;
        }
    irq_restore(f);
    return quiet;
}

typedef char cb_sound_capacity_check[(P_COUNT<=CB_SOUND_PARAM_CAP)?1:-1];
typedef char cb_global_capacity_check[(G_COUNT<=CB_GLOBAL_PARAM_CAP)?1:-1];
void cb_platform_capture(cb_settings_t *s)
{
    uint32_t i;
    s->sound.engine = trk[0].eng_req;
    s->sound.preset = trk[0].preset;
    s->sound.param_count = P_COUNT;
    for (i = 0; i < P_COUNT; i++) s->sound.param[i] = trk[0].p[i];
    s->global_count = G_COUNT;
    for (i = 0; i < G_COUNT; i++) s->global[i] = song.g[i];
    s->sound.live_fx = 0;
    cb_fx_capture(s);
}
