/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include "app.h"
#include "identity.h"
#include "output.h"
#include "persistence.h"
#include "platform.h"
#include "clock.h"
#include "motion.h"
#include "banks.h"
static cb_core_t cb_core;
static cb_motion_t cb_motion;
static cb_settings_t cb_settings;
static cb_screen_t cb_snapshot;
static uint32_t cb_app_buttons, cb_physical_pads, cb_ring_pads;
static uint8_t cb_latch, cb_save_requested, cb_save_done;
/* Remember the key changed on DOWN, even if focus moves before HOLD. */
static uint8_t cb_modifier_pad[4],cb_modifier_combo;
static cb_result_t cb_save_result;
static cb_save_clock_t cb_autosave;
static uint32_t cb_audio_seen;
static volatile uint8_t cb_flash_busy;
static uint8_t cb_backup_busy, cb_bank_restore_pending;
static cb_bank_t cb_observed_bank;
static uint32_t cb_current_bank_fingerprint;
static uint8_t cb_revert_requested, cb_restore_done, cb_reset_armed, cb_restore_chord;
static uint32_t cb_save_down, cb_reset_at;
static uint8_t cb_reset_pad;
/* ROUTING editor: destination row, voice cursor; USB restore hands a matrix to control. */
static uint8_t cb_route_dest, cb_route_cursor, cb_route_restore_pending;
static cb_route_t cb_restored_route[CB_ROUTE_COUNT];
static uint8_t cb_route_empty(const cb_route_t *r)
{
    uint32_t d;
    for (d = 0; d < CB_ROUTE_COUNT; d++) if (r[d].voices) return 0;
    return 1;
}
static void cb_route_patchboy(cb_route_t *r, uint8_t base)
{
    uint32_t d;
    for (d = 0; d < CB_ROUTE_COUNT; d++)
        r[d] = (cb_route_t){(uint8_t)((base + d) & 15u), (uint8_t)(1u << d)};
}
static cb_settings_t cb_restored_settings;
static cb_bank_t cb_restored_bank;
/* Options deliberately share the app snapshot seam with the later pixel UI. */
enum { CB_OPT_BARE, CB_OPT_RESET, CB_OPT_VELOCITY, CB_OPT_MIDI_OUT,
       CB_OPT_MIDI_CHANNEL, CB_OPT_MIDI_IN, CB_OPT_CLOCK, CB_OPT_MOTION, CB_OPT_SPLASH, CB_OPT_ABOUT, CB_OPT_COUNT };
static void cb_option_edit(int16_t delta);

static void cb_text_copy(char *d, const char *s, uint32_t n)
{
    uint32_t i = 0;
    while (i + 1 < n && s[i]) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}
#include "seq.c"
/* Sequencer: record 0 plays; 1..16 follow user slots 01..16. The control context
 * owns them; the main loop saves a copy when quiet. */
static cb_seq_t cb_seqs[CB_SEQ_RECORDS], cb_seq_undo, cb_seq_saving[CB_SEQ_RECORDS];
static uint8_t cb_seq_buf[CB_SEQ_STORE_SIZE];
static cb_seq_player_t cb_seq_player;
static uint32_t cb_seq_shared, cb_seq_clear_at;
static uint8_t cb_seq_dirty, cb_seq_armed, cb_seq_cursor, cb_seq_clear_armed, cb_seq_clock_seen;
static void cb_seq_press(void *ctx, uint8_t pad)
{
    uint8_t selected = cb_core.selected_pad;
    (void)ctx;
    /* A latched or ringing key is not the sequencer's to release later. */
    if ((cb_core.held & (1u << pad)) && !(cb_physical_pads & (1u << pad)))
        cb_seq_shared |= 1u << pad;
    cb_core_press(&cb_core, pad, cb_settings.velocity);
    cb_core.selected_pad = selected; /* K1-K4 keep editing the key you chose */
}
static void cb_seq_release(void *ctx, uint8_t pad)
{
    uint8_t selected = cb_core.selected_pad;
    (void)ctx;
    if (cb_seq_shared & (1u << pad)) {
        cb_seq_shared &= ~(1u << pad);
        return;
    }
    if (cb_physical_pads & (1u << pad))
        return; /* the player still holds it; their release ends it */
    cb_core_release(&cb_core, pad);
    cb_core.selected_pad = selected;
}
static const cb_seq_sink_t cb_seq_sink = {0, cb_seq_press, cb_seq_release};
static void cb_seq_edited(uint32_t ms)
{
    cb_seq_dirty = 1;
    cb_autosave.edit = ms;
}
static void cb_seq_transport(void)
{
    uint8_t internal = !cb_settings.clock_source;
    if (cb_seq_player.playing) {
        cb_seq_stop(&cb_seq_player, &cb_seq_sink);
        if (internal) cb_platform_midi(0xFC, 0, 0);
        cb_text_copy(cb_snapshot.message, "SEQ STOPPED", sizeof cb_snapshot.message);
        return;
    }
    if (cb_seq_empty(&cb_seqs[0]) && !(cb_seq_armed && cb_snapshot.view == CB_VIEW_SEQ)) {
        cb_text_copy(cb_snapshot.message, "SEQ EMPTY: TAP REC", sizeof cb_snapshot.message);
        return;
    }
    cb_seq_clock_seen = cb_clock_running();
    if (internal) {
        cb_platform_midi(0xFA, 0, 0);
        cb_seq_start(&cb_seq_player, &cb_seqs[0], &cb_seq_sink);
    } else {
        /* External clock: wait at step 1 for its Start / running pulses. */
        cb_seq_player.playing = 1; cb_seq_player.pos = 0; cb_seq_player.phase = 0;
        if (cb_seq_clock_seen) cb_seq_start(&cb_seq_player, &cb_seqs[0], &cb_seq_sink);
    }
    cb_text_copy(cb_snapshot.message, "SEQ PLAYING", sizeof cb_snapshot.message);
}
static void cb_seq_step_write(uint8_t value, uint32_t ms)
{
    cb_seq_t *q = &cb_seqs[0];
    if (cb_seq_cursor >= q->length) cb_seq_cursor = 0;
    q->step[cb_seq_cursor] = value;
    cb_seq_cursor = (uint8_t)((cb_seq_cursor + 1u) % q->length);
    cb_seq_edited(ms);
}
#include "bank_browser.c"
static void cb_app_panic(void)
{
    /* Output still needs all claims when it builds its panic note-offs. */
    cb_output_panic();
    cb_motion_panic(&cb_motion);
    cb_core_panic(&cb_core);
    cb_seq_forget(&cb_seq_player); /* still playing: the next step presses again */
    cb_seq_shared = 0;
    cb_latch = 0;
    cb_physical_pads = cb_ring_pads = 0;
}
static void cb_release_latched(uint8_t keep_ring)
{
    uint32_t i, released = cb_core.held & ~cb_physical_pads;
    if (cb_seq_player.sounding < CB_PAD_COUNT)
        released &= ~(1u << cb_seq_player.sounding); /* the sequencer's chord ends at its next step */
    if (keep_ring && cb_settings.mode == CB_MODE_STRUM && cb_settings.strum.let_ring)
        released &= ~cb_ring_pads;
    cb_ring_pads &= ~released;
    /* Keep edit focus when disabling latch without a new pad press. */
    uint8_t selected = cb_core.selected_pad;
    for (i = 0; i < CB_PAD_COUNT; i++)
        if (released & (1u << i))
            cb_core_release(&cb_core, (uint8_t)i);
    cb_core.selected_pad = selected;
}
static int32_t cb_limit(int32_t n, int32_t lo, int32_t hi)
{
    return n < lo ? lo : n > hi ? hi : n;
}
static uint8_t cb_wrap(int32_t n, uint8_t count)
{
    n %= count;
    return (uint8_t)(n < 0 ? n + count : n);
}
static void cb_track_bank_edits(uint32_t ms)
{
    if (memcmp(&cb_core.bank, &cb_observed_bank, sizeof cb_observed_bank)) {
        cb_observed_bank = cb_core.bank;
        cb_current_bank_fingerprint=cb_bank_fingerprint(&cb_core.bank);
        cb_autosave.edit = ms;
    }
}
static void cb_open_banks(void)
{
    cb_platform_fx_action(0);cb_snapshot.view=CB_VIEW_BANKS;cb_bank_confirm=0;
    cb_text_copy(cb_snapshot.message,"HOLD SEL: BANKS / SEQ: SEQUENCE",sizeof cb_snapshot.message);
}
static void cb_quality_step(int16_t delta)
{
    /* cb_chord_name's masks: maj/add9/maj7/maj9/7/9/sus4/9sus4,
     * then m/m(add9)/m7/m9/m(maj7)/m(maj9)/m7b5/dim7. */
    static const uint8_t order[]={0,8,4,12,2,10,6,14,1,9,3,11,5,13,7,15};
    uint8_t pad=cb_core_selected(&cb_core),at;cb_pad_memory_t m;
    if(pad>=CB_PAD_COUNT) return;
    m=cb_core.bank.pad[pad];
    for(at=0;at<16 && order[at]!=m.modifiers;at++) {}
    m.modifiers=order[cb_wrap((int32_t)at+delta,16)];cb_core_set_pad(&cb_core,pad,&m);
}
static void cb_shape(uint8_t knob, int16_t delta)
{
    uint8_t selected = cb_core_selected(&cb_core);
    cb_pad_memory_t m;
    if (selected >= CB_PAD_COUNT || !delta)
        return;
    m = cb_core.bank.pad[selected];
    if (knob == 0)
        m.octave = (int8_t)cb_limit((int32_t)m.octave + delta, -3, 3);
    else if (knob == 1)
        m.spread = (uint8_t)cb_limit((int32_t)m.spread + delta, 0, 3);
    else if (knob == 2) {
        m.inversion = cb_wrap((int32_t)m.inversion + delta, cb_chord_inversions(&m));
    } else if (knob == 3)
        m.voicing = cb_wrap((int32_t)m.voicing + delta, CB_VOICING_COUNT);
    cb_core_set_pad(&cb_core, selected, &m);
}
void cb_app_init(void)
{
    cb_note_sink_t sink = cb_output_sink();
    cb_result_t session_loaded;
    cb_input_reset();
    cb_app_buttons = cb_physical_pads = cb_ring_pads = 0;
    cb_latch = cb_save_requested = cb_save_done = cb_modifier_combo = 0;
    {unsigned i;for(i=0;i<4;i++) cb_modifier_pad[i]=CB_NO_PAD;}
    cb_revert_requested = cb_restore_done = cb_reset_armed = cb_restore_chord = 0;
    cb_autosave = (cb_save_clock_t){0};
    cb_audio_seen = cb_platform_audio_revision();
    cb_backup_busy = cb_bank_restore_pending = cb_flash_busy = 0;
    cb_motion_init(&cb_motion, &sink);
    cb_output_voice_source(cb_motion_voice, &cb_motion);
    cb_core_init(&cb_core, 0);
    cb_settings = (cb_settings_t){0};
    cb_settings.velocity = 100;
    cb_settings.midi_out = 1;
    cb_settings.midi_in_channel = 16;
    cb_settings.bpm = 120;
    cb_settings.hold_ms = 400;
    cb_settings.motion = 1;
    cb_settings.atmosphere = 1;
    cb_settings.arp = (cb_arp_t){2, 0, 70, 1};
    cb_settings.strum = (cb_strum_t){40, 0, 0, 0};
    session_loaded=cb_persistence_load_settings(&cb_settings);
    if (cb_persistence_load_route(cb_settings.route) != CB_OK)
        cb_route_patchboy(cb_settings.route, cb_settings.midi_channel);
    cb_route_dest = cb_route_cursor = cb_route_restore_pending = 0;
    cb_persistence_load_bank(&cb_core.bank);
    cb_observed_bank = cb_core.bank;
    cb_current_bank_fingerprint=cb_bank_fingerprint(&cb_core.bank);
    cb_bank_browser_init();
    {
        uint32_t i;
        int n = cb_store_read(CB_STORE_SEQ, cb_seq_buf, sizeof cb_seq_buf);
        if (n < 0 || cb_seq_store_decode(cb_seqs, cb_seq_buf, (uint32_t)n) != CB_OK)
            for (i = 0; i < CB_SEQ_RECORDS; i++) cb_seq_clear(&cb_seqs[i]);
        cb_seq_undo = cb_seqs[0];
        cb_seq_player_init(&cb_seq_player);
        cb_seq_shared = cb_seq_clear_at = 0;
        cb_seq_dirty = cb_seq_armed = cb_seq_cursor = cb_seq_clear_armed = cb_seq_clock_seen = 0;
    }
    if (session_loaded==CB_OK) cb_platform_sound(&cb_settings.sound);
    cb_core_set_bare(&cb_core, cb_settings.bare_key);
    cb_output_globals(&cb_settings);
    cb_platform_patch_boot();
    cb_snapshot = (cb_screen_t){0};
    cb_snapshot.selected_pad = 7;
    cb_text_copy(cb_snapshot.message, CHORDBOY_VERSION, sizeof cb_snapshot.message);
    cb_app_control(0, 0); /* Publish the silent C4 preview before the first draw. */
}
void cb_app_control(uint32_t frames, uint32_t ms)
{
    cb_event_t e;
    cb_bank_finish();
    {
        uint8_t running = cb_clock_running();
        /* External Start (or clock returning) restarts a playing sequence at step 1. */
        if (cb_seq_player.playing && cb_settings.clock_source && running && !cb_seq_clock_seen)
            cb_seq_start(&cb_seq_player, &cb_seqs[0], &cb_seq_sink);
        cb_seq_clock_seen = running;
        cb_seq_advance(&cb_seq_player, &cb_seqs[0], &cb_seq_sink, frames, cb_clock_beat_samples());
        if (cb_seq_player.rec_pad != CB_NO_PAD) cb_seq_edited(ms); /* ties written while held */
    }
    cb_motion_sync(&cb_motion, &cb_core, &cb_settings, cb_clock_beat_samples(), cb_clock_running());
    cb_motion_advance(&cb_motion, frames);
    if (cb_save_done) {
        cb_save_done = 0;
        cb_text_copy(cb_snapshot.message, cb_save_result == CB_OK ? "SAVED" :
                     cb_save_result == CB_UNAVAILABLE ? "SAVE: persistence pending" : "SAVE FAILED",
                     sizeof cb_snapshot.message);
    }
    if (cb_bank_restore_pending) {
        cb_bank_restore_pending=0; cb_app_panic();
        cb_core_set_bank(&cb_core,&cb_restored_bank); cb_core.dirty=0;
        cb_library.has_undo=0;
        cb_observed_bank=cb_core.bank;cb_current_bank_fingerprint=cb_bank_fingerprint(&cb_core.bank);
    }
    if (cb_route_restore_pending) {
        uint32_t d;
        cb_route_restore_pending = 0;
        for (d = 0; d < CB_ROUTE_COUNT; d++) cb_settings.route[d] = cb_restored_route[d];
        cb_output_globals(&cb_settings); /* panics on the old routing if it changed */
    }
    if (cb_restore_done) {
        cb_restore_done = 0;
        cb_app_panic();
        if (cb_platform_sound(&cb_restored_settings.sound) == CB_OK &&
            cb_output_globals(&cb_restored_settings) == CB_OK) {
            cb_settings = cb_restored_settings;
            cb_library.origin=cb_restored_origin; cb_library.has_undo=0;
            cb_core_set_bank(&cb_core, &cb_restored_bank);
            cb_core.dirty = 0;
            cb_core_set_bare(&cb_core, cb_settings.bare_key);
            cb_observed_bank = cb_core.bank;cb_current_bank_fingerprint=cb_bank_fingerprint(&cb_core.bank);
            cb_text_copy(cb_snapshot.message, "SESSION RESTORED", sizeof cb_snapshot.message);
        } else cb_text_copy(cb_snapshot.message, "RESTORE INVALID", sizeof cb_snapshot.message);
    }
    /* Restore has a fixed 1 s threshold, independent of the configurable hold. */
    if (cb_restore_chord && (cb_app_buttons & (1u << CB_BTN_SAVE)) &&
        (cb_app_buttons & (1u << CB_BTN_GLO)) && ms - cb_save_down >= 1000u) {
        cb_revert_requested = 1;
        cb_restore_chord = 0;
    }
    cb_input_tick(ms, cb_settings.hold_ms);
    while (cb_input_take(&e)) {
        uint32_t mask = e.id < CB_BUTTON_COUNT ? 1u << e.id : 0;
        if (e.kind == CB_EV_PANIC) {
            cb_app_buttons = cb_buttons; /* Recover dropped button releases on queue overflow. */
            cb_app_panic();
            if (cb_seq_player.playing) {
                cb_seq_stop(&cb_seq_player, &cb_seq_sink);
                if (!cb_settings.clock_source) cb_platform_midi(0xFC, 0, 0);
            }
            cb_text_copy(cb_snapshot.message,"PANIC",sizeof cb_snapshot.message);
            cb_snapshot.notice_id++;
        } else if (e.kind == CB_EV_PAD_DOWN && e.id < CB_PAD_COUNT) {
            cb_release_latched(0);
            cb_motion_sync(&cb_motion, &cb_core, &cb_settings, cb_clock_beat_samples(), cb_clock_running());
            cb_physical_pads |= 1u << e.id;
            cb_core_press(&cb_core, e.id, cb_settings.velocity);
            if (cb_seq_armed && cb_snapshot.view == CB_VIEW_SEQ) {
                if (cb_seq_player.playing) {
                    cb_seq_record(&cb_seq_player, &cb_seqs[0], &cb_seq_sink, e.id, cb_clock_beat_samples());
                    cb_seq_edited(ms);
                } else cb_seq_step_write(e.id, ms);
            }
        } else if (e.kind == CB_EV_PAD_UP && e.id < CB_PAD_COUNT) {
            cb_physical_pads &= ~(1u << e.id);
            cb_seq_record_release(&cb_seq_player, e.id);
            if (cb_seq_player.playing && cb_seq_player.sounding == e.id) {
                /* the sequencer still plays this key until its next step */
            } else if (cb_motion.pad[e.id].manual)
                cb_core_release(&cb_core, e.id);
            else if (cb_settings.mode == CB_MODE_STRUM && cb_settings.strum.let_ring)
                cb_ring_pads |= 1u << e.id;
            else if (!cb_latch)
                cb_core_release(&cb_core, e.id);
            {
                uint8_t target = cb_motion_target(&cb_core, cb_physical_pads);
                if (target != CB_NO_PAD) cb_core.selected_pad = target;
            }
        } else if (e.kind == CB_EV_BUTTON_DOWN && e.id < CB_BUTTON_COUNT) {
            uint8_t glo = !!(cb_app_buttons & (1u << CB_BTN_GLO));
            cb_app_buttons |= mask;
            if(e.id<=CB_BTN_LFO) {
                cb_modifier_pad[e.id]=CB_NO_PAD;
                cb_modifier_combo=(uint8_t)((cb_modifier_combo & ~mask) | (glo?mask:0));
            }
            if(glo && e.id==CB_BTN_SEQ) cb_open_banks();
            if(cb_snapshot.view==CB_VIEW_BANKS && !glo) {
                if(e.id==CB_BTN_PLAY) cb_bank_queue(CB_BANK_LOAD,ms);
                if(e.id==CB_BTN_ARP) cb_bank_queue(CB_BANK_UNDO,ms);
            } else if (!glo && e.id == CB_BTN_PLAY) cb_seq_transport();
            if (e.id == CB_BTN_SAVE) {
                cb_save_down = e.ms;
                cb_restore_chord = glo;
            }
            if (glo && e.id <= CB_BTN_LFO) {
                if (e.id == CB_BTN_FX) {
                    cb_platform_fx_action(0);
                    cb_snapshot.view = CB_VIEW_FX;
                }
                if (e.id == CB_BTN_LFO) {
                    cb_latch ^= 1u;
                    if (!cb_latch)
                        cb_release_latched(1);
                }
            } else if (e.id <= CB_BTN_LFO && cb_snapshot.view == CB_VIEW_PERFORMANCE) {
                cb_modifier_pad[e.id]=cb_core_selected(&cb_core);
                cb_core_toggle(&cb_core, cb_modifier_pad[e.id], (uint8_t)mask);
            }
            if (e.id == CB_BTN_EDIT && cb_snapshot.view != CB_VIEW_FX) {
                cb_snapshot.view = CB_VIEW_SOUND; cb_snapshot.sound_browser=0;
            }
        } else if (e.kind == CB_EV_BUTTON_UP) {
            cb_app_buttons &= ~mask;
            if(e.id<=CB_BTN_LFO) {cb_modifier_pad[e.id]=CB_NO_PAD;cb_modifier_combo&=(uint8_t)~mask;}
            if (e.id == CB_BTN_GLO || e.id == CB_BTN_SAVE) cb_restore_chord = 0;
            if ((e.id == CB_BTN_OCT_MINUS && cb_snapshot.view == CB_VIEW_STRUM_PARAMS) ||
                ((e.id == CB_BTN_OCT_PLUS || e.id == CB_BTN_ARP) && cb_snapshot.view == CB_VIEW_ARP_PARAMS))
                cb_snapshot.view = CB_VIEW_PERFORMANCE;
        } else if (e.kind == CB_EV_HOLD) {
            uint32_t oct = (1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS);
            if(e.id<=CB_BTN_LFO && !(cb_modifier_combo & mask)) {
                if(cb_modifier_pad[e.id]<CB_PAD_COUNT)
                    cb_core_toggle(&cb_core,cb_modifier_pad[e.id],(uint8_t)mask);
                cb_modifier_pad[e.id]=CB_NO_PAD;
                if(e.id==CB_BTN_FX) {cb_platform_fx_action(0);cb_snapshot.view=CB_VIEW_FX;}
                else if(e.id==CB_BTN_SEL) cb_open_banks();
                else if(e.id==CB_BTN_ENV) {cb_platform_fx_action(0);cb_snapshot.view=CB_VIEW_SOUND;cb_snapshot.sound_browser=0;}
                else {
                    cb_latch^=1u;if(!cb_latch) cb_release_latched(1);
                }
            }
            if(e.id==CB_BTN_ARP && cb_snapshot.view!=CB_VIEW_BANKS && (cb_app_buttons & oct)!=oct &&
               !(cb_app_buttons & (1u<<CB_BTN_GLO))) {
                cb_platform_fx_action(0);cb_snapshot.view=CB_VIEW_ARP_PARAMS;
            }
            /* A panic combo must not reopen a parameter panel on continued hold. */
            if ((cb_app_buttons & oct) != oct &&
                (cb_snapshot.view == CB_VIEW_PERFORMANCE || cb_snapshot.view == CB_VIEW_ARP_PARAMS ||
                 cb_snapshot.view == CB_VIEW_STRUM_PARAMS)) {
                if (e.id == CB_BTN_OCT_PLUS)
                    cb_snapshot.view = CB_VIEW_ARP_PARAMS;
                if (e.id == CB_BTN_OCT_MINUS)
                    cb_snapshot.view = CB_VIEW_STRUM_PARAMS;
            }
            if (e.id == CB_BTN_REC && cb_snapshot.view == CB_VIEW_SEQ) {
                if (cb_seq_clear_armed && ms - cb_seq_clear_at <= 3000u) {
                    uint32_t i;
                    for (i = 0; i < CB_SEQ_STEPS; i++) cb_seqs[0].step[i] = CB_SEQ_REST;
                    cb_seq_cursor = 0; cb_seq_clear_armed = 0; cb_seq_edited(ms);
                    cb_text_copy(cb_snapshot.message, "SEQUENCE CLEARED", sizeof cb_snapshot.message);
                } else {
                    cb_seq_clear_armed = 1; cb_seq_clear_at = ms;
                    cb_text_copy(cb_snapshot.message, "HOLD REC AGAIN: CLEAR", sizeof cb_snapshot.message);
                }
            }
            if (e.id == CB_BTN_SAVE && !(cb_app_buttons & (1u << CB_BTN_GLO))) {
                if(cb_snapshot.view==CB_VIEW_BANKS) cb_bank_queue(CB_BANK_STORE,ms);
                else cb_save_requested = 1;
                if(cb_snapshot.view!=CB_VIEW_BANKS) cb_text_copy(cb_snapshot.message,"SAVE: WAITING FOR QUIET",sizeof cb_snapshot.message);
            }
        } else if (e.kind == CB_EV_TAP) {
            if(e.id==CB_BTN_SEQ) {
                cb_platform_fx_action(0);cb_snapshot.view=CB_VIEW_SEQ;cb_seq_armed=cb_seq_clear_armed=0;
                cb_text_copy(cb_snapshot.message,"SEQ: SEQUENCE / REC: RECORD",sizeof cb_snapshot.message);
            }
            else if(cb_snapshot.view==CB_VIEW_BANKS) {
                if(e.id==CB_BTN_REC) cb_bank_queue(CB_BANK_CLEAR,ms);
            } else if(e.id==CB_BTN_ARP && !(cb_app_buttons & (1u<<CB_BTN_GLO))) {
                cb_settings.mode=cb_settings.mode==CB_MODE_ARP?CB_MODE_OFF:CB_MODE_ARP;
            } else if (e.id == CB_BTN_REC && !(cb_app_buttons & (1u << CB_BTN_GLO))) {
                if (cb_snapshot.view != CB_VIEW_SEQ) {
                    cb_platform_fx_action(0);
                    cb_snapshot.view = CB_VIEW_SEQ; cb_seq_armed = 1;
                } else cb_seq_armed ^= 1u;
                if (cb_seq_cursor >= cb_seqs[0].length) cb_seq_cursor = 0;
                cb_text_copy(cb_snapshot.message, !cb_seq_armed ? "REC OFF" :
                             cb_seq_player.playing ? "REC: PLAY KEYS" : "REC: KEY WRITES STEP",
                             sizeof cb_snapshot.message);
            }
            if ((e.id == CB_BTN_OCT_MINUS || e.id == CB_BTN_OCT_PLUS) && cb_snapshot.view == CB_VIEW_SEQ &&
                cb_seq_armed && !cb_seq_player.playing)
                cb_seq_step_write(e.id == CB_BTN_OCT_MINUS ? CB_SEQ_REST : CB_SEQ_TIE, ms);
            if (e.id == CB_BTN_HOME) {
                cb_platform_fx_action(0);
                cb_snapshot.view = CB_VIEW_PERFORMANCE;
            }
            if (cb_snapshot.view == CB_VIEW_FX && e.id == CB_BTN_EDIT) cb_platform_fx_action(1);
            if ((cb_snapshot.view == CB_VIEW_FX || cb_snapshot.view == CB_VIEW_SOUND) && e.id == CB_BTN_SAVE) cb_platform_fx_action(2);
            if (e.id == CB_BTN_GLO)
                cb_snapshot.view = CB_VIEW_OPTIONS;
            if (e.id == CB_BTN_OCT_PLUS && cb_snapshot.view == CB_VIEW_OPTIONS &&
                cb_snapshot.option_index == CB_OPT_MIDI_CHANNEL && cb_settings.midi_out == CB_MIDI_OUT_MATRIX) {
                cb_snapshot.view = CB_VIEW_ROUTING;
                cb_text_copy(cb_snapshot.message, "SELECT: DEST / K3: VOICE", sizeof cb_snapshot.message);
            } else if (e.id == CB_BTN_OCT_PLUS && cb_snapshot.view == CB_VIEW_OPTIONS &&
                cb_snapshot.option_index == CB_OPT_RESET) {
                if (cb_reset_armed && cb_reset_pad==cb_core_selected(&cb_core) && ms - cb_reset_at <= 2000u) {
                    cb_core_reset_key(&cb_core); cb_reset_armed = 0;
                    cb_text_copy(cb_snapshot.message, "KEY RESET", sizeof cb_snapshot.message);
                } else {
                    cb_reset_armed = 1; cb_reset_at = ms; cb_reset_pad=cb_core_selected(&cb_core);
                    cb_text_copy(cb_snapshot.message, "OCT+ AGAIN: RESET KEY", sizeof cb_snapshot.message);
                }
            } else if (e.id == CB_BTN_OCT_PLUS && cb_snapshot.view == CB_VIEW_PERFORMANCE)
                cb_settings.mode = cb_settings.mode == CB_MODE_ARP ? CB_MODE_OFF : CB_MODE_ARP;
            if (e.id == CB_BTN_OCT_MINUS && cb_snapshot.view == CB_VIEW_PERFORMANCE)
                cb_settings.mode = cb_settings.mode == CB_MODE_STRUM ? CB_MODE_NONE :
                                   cb_settings.mode == CB_MODE_NONE ? CB_MODE_OFF : CB_MODE_STRUM;
        } else if (e.kind == CB_EV_ENCODER) {
            if(cb_snapshot.view==CB_VIEW_BANKS) {
                if(e.id==CB_ENC_SELECT) {
                    cb_bank_index=cb_wrap((int32_t)cb_bank_index+e.delta,CB_FACTORY_COUNT+CB_USER_BANK_COUNT);
                    cb_bank_confirm=0;
                }
            } else if (cb_snapshot.view == CB_VIEW_FX &&
                (e.id == CB_ENC_PRESETS || e.id == CB_ENC_SELECT)) {
                cb_platform_fx_page(e.delta);
            } else if (cb_snapshot.view == CB_VIEW_OPTIONS) {
                if (e.id == CB_ENC_SELECT) {
                    cb_snapshot.option_index = cb_wrap((int32_t)cb_snapshot.option_index + e.delta, CB_OPT_COUNT);
                    cb_reset_armed = 0;
                } else if (e.id >= CB_ENC_K1 && e.id <= CB_ENC_K4) cb_option_edit(e.delta);
            } else if (cb_snapshot.view == CB_VIEW_ROUTING &&
                       (e.id == CB_ENC_SELECT || (e.id >= CB_ENC_K1 && e.id <= CB_ENC_K3))) {
                cb_route_t *r = &cb_settings.route[cb_route_dest];
                if (e.id == CB_ENC_SELECT)
                    cb_route_dest = cb_wrap((int32_t)cb_route_dest + e.delta, CB_ROUTE_COUNT);
                else if (e.id == CB_ENC_K2)
                    cb_route_cursor = cb_wrap((int32_t)cb_route_cursor + e.delta, CB_MAX_NOTES);
                else {
                    if (e.id == CB_ENC_K1)
                        r->channel = (uint8_t)cb_limit((int32_t)r->channel + e.delta, 0, 15);
                    else
                        r->voices ^= (uint8_t)(1u << cb_route_cursor);
                    cb_snapshot.settings_dirty = 1;
                    cb_output_globals(&cb_settings); /* releases notes on the old routing */
                }
            } else if (cb_snapshot.view == CB_VIEW_SEQ &&
                       (e.id == CB_ENC_SELECT || e.id == CB_ENC_K1 || e.id == CB_ENC_K2)) {
                cb_seq_t *q = &cb_seqs[0];
                if (e.id == CB_ENC_SELECT)
                    cb_seq_cursor = cb_wrap((int32_t)cb_seq_cursor + e.delta, q->length);
                else if (e.id == CB_ENC_K1) {
                    q->length = (uint8_t)cb_limit((int32_t)q->length + e.delta, 1, CB_SEQ_STEPS);
                    if (cb_seq_cursor >= q->length) cb_seq_cursor = (uint8_t)(q->length - 1u);
                    cb_seq_edited(ms);
                } else {
                    uint8_t old = q->rate;
                    q->rate = (uint8_t)cb_limit((int32_t)old + e.delta, 0, CB_SEQ_RATE_COUNT - 1);
                    /* Keep the playhead's fraction of the current step. */
                    cb_seq_player.phase = (cb_seq_player.phase >> old) << q->rate;
                    cb_seq_edited(ms);
                }
            } else if (e.id == CB_ENC_PRESETS) {
                uint8_t engine=!!(cb_app_buttons & (1u << CB_BTN_GLO));
                if(cb_platform_browse_ready(e.delta,engine)) {
                    cb_app_panic();
                    cb_platform_browse(e.delta,engine);
                }
                cb_snapshot.view = CB_VIEW_SOUND; cb_snapshot.sound_browser=engine?2:1;
            } else if (e.id >= CB_ENC_K1 && e.id <= CB_ENC_K4) {
                uint8_t k = e.id - CB_ENC_K1;
                uint32_t oct = cb_app_buttons & ((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS));
                if(cb_snapshot.view==CB_VIEW_ARP_PARAMS && (cb_app_buttons & (1u<<CB_BTN_ARP)) && !oct)
                    cb_motion_edit(&cb_settings,1,k,e.delta);
                else if ((oct == (1u << CB_BTN_OCT_PLUS) || oct == (1u << CB_BTN_OCT_MINUS)) &&
                    (cb_snapshot.view == CB_VIEW_PERFORMANCE || cb_snapshot.view == CB_VIEW_ARP_PARAMS ||
                     cb_snapshot.view == CB_VIEW_STRUM_PARAMS)) {
                    cb_motion_edit(&cb_settings, oct == (1u << CB_BTN_OCT_PLUS), k, e.delta);
                    cb_snapshot.view = oct == (1u << CB_BTN_OCT_PLUS) ? CB_VIEW_ARP_PARAMS : CB_VIEW_STRUM_PARAMS;
                } else if (cb_snapshot.view == CB_VIEW_FX)
                    cb_platform_fx_edit(k, e.delta);
                else if (cb_snapshot.view == CB_VIEW_SOUND && cb_snapshot.sound_browser==1)
                    cb_platform_fx_send(k, e.delta);
                else if (cb_snapshot.view == CB_VIEW_SOUND && !cb_snapshot.sound_browser)
                    cb_platform_fx_edit(k+4, e.delta);
                else if (cb_snapshot.view == CB_VIEW_PERFORMANCE &&
                         !(cb_app_buttons & ((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS))))
                    cb_shape(k, e.delta);
            } else if(e.id==CB_ENC_ALGORITHM && cb_snapshot.view==CB_VIEW_PERFORMANCE)
                cb_quality_step(e.delta);
            else if (e.id == CB_ENC_SELECT && cb_physical_pads &&
                       cb_snapshot.view == CB_VIEW_PERFORMANCE &&
                       !(cb_app_buttons & (1u << CB_BTN_GLO))) {
                uint8_t target = cb_motion_target(&cb_core, cb_physical_pads);
                if (target != CB_NO_PAD) {
                    cb_core.selected_pad = target;
                    cb_motion_wheel(&cb_motion, target, e.delta);
                }
            } else if (e.id == CB_ENC_SELECT && !cb_physical_pads &&
                       cb_snapshot.view == CB_VIEW_PERFORMANCE &&
                       !(cb_app_buttons & (1u << CB_BTN_GLO))) {
                cb_settings.bpm = (uint16_t)cb_limit((int32_t)cb_settings.bpm + e.delta, 40, 240);
                cb_output_globals(&cb_settings);
            }
        } else if (e.kind == CB_EV_MIDI)
            cb_output_midi((uint8_t)e.source, e.status, e.data1, e.data2);
        if (cb_ring_pads && (cb_settings.mode != CB_MODE_STRUM || !cb_settings.strum.let_ring)) {
            if (!cb_latch) cb_release_latched(0);
            cb_ring_pads = 0;
        }
        cb_track_bank_edits(ms); /* Also observe edits undone later in this same input batch. */
        cb_motion_sync(&cb_motion, &cb_core, &cb_settings, cb_clock_beat_samples(), cb_clock_running());
    }
    cb_track_bank_edits(ms);
    if (cb_snapshot.view != CB_VIEW_OPTIONS || cb_snapshot.option_index != CB_OPT_RESET ||
        cb_reset_pad != cb_core_selected(&cb_core) || ms - cb_reset_at > 2000u)
        cb_reset_armed=0;
    if(cb_snapshot.view!=CB_VIEW_BANKS || ms-cb_bank_confirm_at>3000u) cb_bank_confirm=0;
    cb_bank_screen();
    cb_snapshot.bare_key = cb_settings.bare_key;
    cb_snapshot.velocity = cb_settings.velocity;
    cb_snapshot.midi_channel = cb_settings.midi_channel;
    cb_snapshot.midi_in_channel = cb_settings.midi_in_channel;
    cb_snapshot.midi_out = cb_settings.midi_out;
    {
        uint32_t d;
        for (d = 0; d < CB_ROUTE_COUNT; d++) cb_snapshot.route[d] = cb_settings.route[d];
        cb_snapshot.route_dest = cb_route_dest; cb_snapshot.route_cursor = cb_route_cursor;
    }
    cb_snapshot.clock_source = cb_settings.clock_source;
    if (cb_snapshot.view != CB_VIEW_SEQ) cb_seq_armed = cb_seq_clear_armed = 0;
    if (cb_seq_clear_armed && ms - cb_seq_clear_at > 3000u) cb_seq_clear_armed = 0;
    {
        const cb_seq_t *q = &cb_seqs[0];
        uint8_t v;
        if (cb_seq_cursor >= q->length) cb_seq_cursor = 0;
        v = q->step[cb_seq_cursor];
        cb_snapshot.seq_playing = cb_seq_player.playing; cb_snapshot.seq_armed = cb_seq_armed;
        cb_snapshot.seq_pos = cb_seq_player.pos; cb_snapshot.seq_cursor = cb_seq_cursor;
        cb_snapshot.seq_length = q->length; cb_snapshot.seq_rate = q->rate;
        cb_snapshot.seq_clear_armed = cb_seq_clear_armed;
        memcpy(cb_snapshot.seq_steps, q->step, sizeof cb_snapshot.seq_steps);
        if (v < CB_PAD_COUNT)
            cb_chord_name((uint8_t)(CB_PAD_ROOT + v), cb_core.bank.pad[v].modifiers,
                          cb_snapshot.seq_cursor_name, sizeof cb_snapshot.seq_cursor_name);
        else cb_text_copy(cb_snapshot.seq_cursor_name, v == CB_SEQ_TIE ? "TIE" : "REST",
                          sizeof cb_snapshot.seq_cursor_name);
    }
    cb_snapshot.reset_armed = cb_reset_armed && cb_reset_pad==cb_core_selected(&cb_core) && ms - cb_reset_at <= 2000u;
    cb_snapshot.revision++;
    cb_snapshot.held_pads = cb_physical_pads;
    cb_snapshot.sounding_pads = cb_core.held;
    cb_snapshot.latch = cb_latch;
    cb_snapshot.manual_pads = 0;
    {
        uint8_t p;
        for (p = 0; p < CB_PAD_COUNT; p++)
            if (cb_motion.pad[p].manual) cb_snapshot.manual_pads |= 1u << p;
    }
    cb_snapshot.selected_pad = cb_core_selected(&cb_core);
    cb_snapshot.active = !!cb_core.held;
    cb_snapshot.bank_dirty = cb_core.dirty;
    cb_snapshot.bpm = cb_clock_bpm();
    cb_snapshot.mode = cb_settings.mode;
    cb_snapshot.motion = cb_settings.motion;
    cb_snapshot.atmosphere = cb_settings.atmosphere;
    cb_snapshot.arp = cb_settings.arp;
    cb_snapshot.strum = cb_settings.strum;
    cb_snapshot.held_oct = (uint8_t)((cb_app_buttons >> CB_BTN_OCT_MINUS) & 3u);
    {
        /* The home screen follows the chord that is actually playing: a live key
         * wins, then the sequencer's sounding step, then the selected key. */
        uint8_t shown = cb_snapshot.selected_pad;
        if (!cb_physical_pads && cb_seq_player.playing && cb_seq_player.sounding < CB_PAD_COUNT)
            shown = cb_seq_player.sounding;
        if (shown < CB_PAD_COUNT) {
            cb_snapshot.physical_root = CB_PAD_ROOT + shown;
            cb_snapshot.memory = cb_core.bank.pad[shown];
            cb_core_preview(&cb_core, shown, &cb_snapshot.preview);
            cb_snapshot.sounding = cb_core.owned[shown];
            cb_chord_name(cb_snapshot.physical_root, cb_snapshot.memory.modifiers,
                          cb_snapshot.chord_name, sizeof cb_snapshot.chord_name);
        }
    }
    cb_output_pitches(cb_snapshot.owned_pitch_bits);
    cb_platform_fx_values(cb_snapshot.fx);
    cb_platform_names(cb_snapshot.engine_name, cb_snapshot.preset_name);
    cb_platform_fx_snapshot(&cb_snapshot);
}
static void cb_option_edit(int16_t d)
{
    switch (cb_snapshot.option_index) {
    case CB_OPT_BARE:
        cb_settings.bare_key = (uint8_t)cb_limit((int32_t)cb_settings.bare_key+d,0,1);
        cb_core_set_bare(&cb_core,cb_settings.bare_key); break;
    case CB_OPT_VELOCITY: cb_settings.velocity=(uint8_t)cb_limit((int32_t)cb_settings.velocity+d,1,127); break;
    case CB_OPT_MIDI_OUT:
        cb_settings.midi_out=(uint8_t)cb_limit((int32_t)cb_settings.midi_out+d,0,CB_MIDI_OUT_MATRIX);
        if (cb_settings.midi_out == CB_MIDI_OUT_MATRIX && cb_route_empty(cb_settings.route))
            cb_route_patchboy(cb_settings.route, cb_settings.midi_channel); /* start from PATCHBOY */
        break;
    case CB_OPT_MIDI_CHANNEL:
        if (cb_settings.midi_out == CB_MIDI_OUT_MATRIX) return; /* channels live in ROUTING */
        cb_settings.midi_channel=(uint8_t)cb_limit((int32_t)cb_settings.midi_channel+d,0,15); break;
    case CB_OPT_MIDI_IN: cb_settings.midi_in_channel=(uint8_t)cb_limit((int32_t)cb_settings.midi_in_channel+d,0,16); break;
    case CB_OPT_CLOCK: cb_settings.clock_source=(uint8_t)cb_limit((int32_t)cb_settings.clock_source+d,0,2); break;
    case CB_OPT_MOTION: cb_settings.motion=(uint8_t)cb_limit((int32_t)cb_settings.motion+d,0,1); break;
    case CB_OPT_SPLASH: cb_settings.atmosphere=(uint8_t)cb_limit((int32_t)cb_settings.atmosphere+d,0,1); break;
    case CB_OPT_ABOUT: cb_snapshot.about_index=cb_wrap((int32_t)cb_snapshot.about_index+d,10); return;
    default: return;
    }
    cb_snapshot.settings_dirty = 1;
    if (cb_snapshot.option_index>=CB_OPT_MIDI_OUT && cb_snapshot.option_index<=CB_OPT_CLOCK)
        cb_app_panic();
    cb_output_globals(&cb_settings);
}
void cb_app_service(uint32_t ms)
{
    cb_bank_t bank;
    cb_settings_t settings;
    cb_bank_origin_t origin;
    uint8_t save, due, revert, quiet = cb_platform_quiet();
    uint32_t f = cb_platform_lock();
    uint32_t audio_revision = cb_platform_audio_revision();
    if(audio_revision != cb_audio_seen) quiet=0;
    cb_audio_seen=audio_revision;
    /* Also guard physical/scheduled owners: NONE/gated arp may be silent now. */
    uint8_t bank_save = 0, seq_save = 0;
    uint8_t guard = !!(cb_bank_request || cb_bank_action || cb_bank_done || cb_backup_busy || cb_restore_done || cb_bank_restore_pending || cb_core.held || cb_physical_pads || cb_seq_player.playing || cb_qw != cb_qr || cb_overflow ||
        (cb_app_buttons & ~((1u<<CB_BTN_SAVE)|(1u<<CB_BTN_GLO))));
    due = cb_save_due(&cb_autosave, ms, cb_core.dirty || cb_seq_dirty, quiet, guard);
    save = cb_save_requested && quiet && !guard && ms-cb_autosave.audio>=1000u &&
        (!cb_autosave.wrote || ms-cb_autosave.write>=2000u);
    revert = cb_revert_requested && !cb_restore_done && !cb_backup_busy;
    if (save || due) {
        bank = cb_core.bank;
        settings = cb_settings;
        origin=cb_library.origin;
        bank_save = save || cb_core.dirty;
        seq_save = cb_seq_dirty;
        if (seq_save) memcpy(cb_seq_saving, cb_seqs, sizeof cb_seq_saving);
        cb_platform_capture(&settings);
        if (save) cb_save_requested = 0;
    }
    if (revert) cb_revert_requested = 0;
    cb_platform_unlock(f);
    if (revert) {
        cb_result_t s;
        f = cb_platform_lock(); settings = cb_settings; cb_platform_unlock(f);
        cb_persistence_load_route(settings.route); /* keep the live matrix if none was saved */
        s = cb_persistence_load_settings(&settings);
        cb_result_t b = cb_persistence_load_bank(&bank);
        origin=(cb_bank_origin_t){.fingerprint=0};cb_origin_read(&origin);
        f = cb_platform_lock();
        if (s==CB_OK && b==CB_OK) {
            cb_restored_origin=origin;
            cb_restored_settings = settings; cb_restored_bank = bank; cb_restore_done=1;
        } else cb_text_copy(cb_snapshot.message,"NO SAVED SESSION",sizeof cb_snapshot.message);
        cb_platform_unlock(f);
    } else if (save || due) {
        cb_result_t b = bank_save ? cb_persistence_save_bank(&bank) : CB_OK;
        cb_result_t q = CB_OK;
        cb_result_t s = save && b==CB_OK ? cb_persistence_save_settings(&settings) : b;
        if(save && s==CB_OK) s=cb_origin_write(&origin);
        if(save && s==CB_OK) s=cb_persistence_save_route(settings.route);
        if (seq_save && (b==CB_OK || !bank_save))
            q = cb_seq_store_encode(cb_seq_saving, cb_seq_buf, sizeof cb_seq_buf) == CB_OK &&
                !cb_store_write(CB_STORE_SEQ, cb_seq_buf, CB_SEQ_STORE_SIZE) ? CB_OK : CB_IO_ERROR;
        if (save && s==CB_OK && seq_save) s = q;
        f = cb_platform_lock();
        cb_autosave.wrote = 1; cb_autosave.write = ms;
        if (b==CB_OK && !memcmp(&bank,&cb_core.bank,sizeof bank)) cb_core.dirty=0;
        if (seq_save && q==CB_OK && !memcmp(cb_seq_saving,cb_seqs,sizeof cb_seq_saving)) cb_seq_dirty=0;
        if (save) {
            cb_save_result = s; cb_save_done = 1;
            if (s==CB_OK) cb_snapshot.settings_dirty=0;
        }
        cb_platform_unlock(f);
    }
    cb_platform_patch_service(quiet && !guard && !save && !due && !revert &&
        ms-cb_autosave.audio>=1000u);
    cb_persistence_service(ms, quiet);
    /* Update the shared quiet/service clock before any slot access. */
    cb_bank_browser_service(ms);
}
void cb_app_screen(cb_screen_t *s)
{
    uint32_t f = cb_platform_lock();
    *s = cb_snapshot;
    cb_platform_unlock(f);
}
