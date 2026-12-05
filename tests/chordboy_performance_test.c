/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/chordboy/input.c"
#include "../firmware/chordboy/chord_core.c"
#include "../firmware/chordboy/output.c"
#include "../firmware/chordboy/motion.c"
#include "../firmware/chordboy/persistence.c"
#include "../firmware/chordboy/banks.c"
#include "../firmware/chordboy/app.c"
uint32_t cb_clock_beat_samples(void) { return 2646000u / cb_settings.bpm; }
uint8_t cb_clock_running(void) { return 1; }
uint16_t cb_clock_bpm(void) { return cb_settings.bpm; }
static struct { uint8_t status, note; } stream[4096];
static uint32_t used, now, pads, buttons, saves, in_control;
static cb_bank_t saved_bank;
static cb_settings_t saved_settings;
static uint8_t live[128];
static int16_t fx[4];
static uint32_t audio_revision;
static uint8_t browsed_engine, audio_quiet=1, edit_during_write, fail_write;
static uint32_t transport[2]; /* MIDI Stop, Start */
void cb_platform_note(uint8_t on, uint8_t n, uint8_t vel) { (void)vel; live[n] = on; }
void cb_platform_midi(uint8_t st, uint8_t n, uint8_t vel)
{
    (void)vel;
    if ((st & 0xF0) == 0x90 || (st & 0xF0) == 0x80) {
        assert(used < 4096);
        stream[used].status = st;
        stream[used++].note = n;
    } else if (st == 0xFA || st == 0xFC) transport[st == 0xFA]++;
    else assert((st & 0xF0) == 0xB0); /* channel mode/controller cleanup */
}
void cb_platform_silence(void) { memset(live, 0, sizeof live); }
cb_result_t cb_platform_sound(const cb_sound_t *s) { (void)s; return CB_OK; }
cb_result_t cb_platform_globals(const cb_settings_t *s) { (void)s; return CB_OK; }
void cb_platform_bend(int16_t n) { (void)n; }
void cb_platform_cc(uint8_t a, uint8_t b) { (void)a; (void)b; }
uint32_t cb_platform_audio_revision(void) { return audio_revision; }
uint8_t cb_platform_quiet(void) { return audio_quiet; }
uint32_t cb_platform_lock(void) { return 0; }
void cb_platform_unlock(uint32_t n) { (void)n; }
void cb_platform_names(char *e, char *p) { strcpy(e, "TEST"); strcpy(p, "PAD"); }
uint8_t cb_platform_browse_ready(int16_t d,uint8_t e) { (void)d; (void)e; return 1; }
void cb_platform_browse(int16_t d, uint8_t e) { (void)d; browsed_engine = e; }
void cb_platform_fx_page(int16_t d) { (void)d; }
void cb_platform_fx_action(uint8_t a) { (void)a; }
void cb_platform_fx_snapshot(cb_screen_t *s) { (void)s; }
void cb_platform_patch_boot(void) {}
void cb_platform_patch_service(uint8_t a) { (void)a; }
void cb_platform_fx_edit(uint8_t k, int16_t d) { fx[k] += d; }
void cb_platform_fx_send(uint8_t k, int16_t d) { cb_platform_fx_edit(k,d); }
void cb_platform_fx_values(int16_t v[4]) { memcpy(v, fx, sizeof fx); }
void cb_platform_capture(cb_settings_t *s) { s->sound.engine = 3; }
static uint8_t read_saved;
static uint8_t extra_records[17][CB_SLOT_SIZE];
static uint16_t extra_lengths[17];
static uint8_t seq_record[CB_SEQ_STORE_SIZE];
static uint16_t seq_length, seq_writes;
static uint8_t route_record[CB_ROUTE_SIZE];
static uint16_t route_length, route_writes;
int cb_store_read(uint8_t object, void *p, uint32_t n) {
    if(object==CB_STORE_ROUTE) {
        if(!route_length || n<route_length) return -1;
        memcpy(p,route_record,route_length);return route_length;
    }
    if(object==CB_STORE_SEQ) {
        if(!seq_length || n<seq_length) return -1;
        memcpy(p,seq_record,seq_length);return seq_length;
    }
    if(object==CB_STORE_ORIGIN || object>=CB_STORE_SLOT0) {
        unsigned i=object==CB_STORE_ORIGIN?0:1+object-CB_STORE_SLOT0;
        if(i>=17 || !extra_lengths[i] || n<extra_lengths[i]) return -1;
        memcpy(p,extra_records[i],extra_lengths[i]);return extra_lengths[i];
    }
    if(!read_saved) return -1;
    memset(p,0,n); /* Model a fully initialized backend read for GCC's dataflow. */
    if(object==CB_STORE_BANK) {
        assert(cb_bank_serialize(&saved_bank,p,n)==CB_OK); return CB_BANK_ENCODED_SIZE;
    }
    assert(cb_settings_encode(&saved_settings,p,n)==CB_OK); return CB_SETTINGS_SIZE;
}
int cb_store_write(uint8_t object, const void *p, uint32_t n)
{
    assert(!in_control); saves++;
    if(fail_write) return -1;
    if(edit_during_write && object==CB_STORE_BANK) {
        cb_pad_memory_t m=cb_core.bank.pad[7]; m.octave++;
        cb_core_set_pad(&cb_core,7,&m); edit_during_write=0;
    }
    if(object==CB_STORE_ROUTE) {
        cb_route_t check[CB_ROUTE_COUNT];
        assert(n==CB_ROUTE_SIZE && cb_route_decode(check,p,n)==CB_OK);
        memcpy(route_record,p,n);route_length=(uint16_t)n;route_writes++;
    } else if(object==CB_STORE_SEQ) {
        cb_seq_t check[CB_SEQ_RECORDS];
        assert(n==CB_SEQ_STORE_SIZE && cb_seq_store_decode(check,p,n)==CB_OK);
        memcpy(seq_record,p,n);seq_length=(uint16_t)n;seq_writes++;
    } else if(object==CB_STORE_BANK) assert(cb_bank_deserialize(&saved_bank,p,n)==CB_OK);
    else if(object==CB_STORE_SESSION) assert(cb_settings_decode(&saved_settings,p,n)==CB_OK);
    else {
        unsigned i=object==CB_STORE_ORIGIN?0:1+object-CB_STORE_SLOT0;
        assert(i<17 && n<=CB_SLOT_SIZE);memcpy(extra_records[i],p,n);extra_lengths[i]=(uint16_t)n;
    }
    return 0;
}
static void step(uint32_t p, uint32_t b, int knob, int16_t delta)
{
    int16_t d[CB_ENCODER_COUNT] = {0};
    if (knob >= 0) d[knob] = delta;
    pads = p; buttons = b; now += 10;
    cb_input_panel(p, b, d, now);
    in_control = 1; cb_app_control(32, now); in_control = 0;
}
static void key(uint32_t p) { step(p, buttons, -1, 0); }
static void btn(uint32_t b) { step(pads, b, -1, 0); }
static void turn(uint8_t k, int16_t d) { step(pads, buttons, k, d); }
static void tap(uint8_t b) { btn(1u << b); btn(0); }
static void glo(uint8_t b) { btn(1u << CB_BTN_GLO); btn(buttons | (1u << b)); btn(0); }
static void expect(const int *notes, uint32_t count)
{
    uint32_t i;
    if (used != count) {
        fprintf(stderr, "stream at %u: expected %u got %u:", now, count, used);
        for (i = 0; i < used; i++) fprintf(stderr, " %s%u", stream[i].status == 0x80 ? "-" : "", stream[i].note);
        fputc('\n', stderr);
    }
    assert(used == count);
    for (i = 0; i < count; i++) {
        assert(stream[i].status == (notes[i] < 0 ? 0x80 : 0x90));
        assert(stream[i].note == (notes[i] < 0 ? -notes[i] : notes[i]));
    }
    used = 0;
}
#define EXPECT(...) do { const int v[] = {__VA_ARGS__}; expect(v, sizeof v / sizeof v[0]); } while (0)
static void fresh(void)
{
    cb_app_panic(); cb_app_init();
    pads = buttons = now = used = saves = 0;
}
static int cb_test_sent(unsigned n)
{
    unsigned v;
    for (v = 0; v < 16; v++) if (cb_send_count[v][n]) return 1;
    return 0;
}
static void hold_button(uint8_t b)
{ btn(1u<<b);now+=cb_settings.hold_ms;cb_app_control(0,now);btn(0); }
static void named_controls(void)
{
    static const cb_view_t views[]={CB_VIEW_FX,CB_VIEW_BANKS,CB_VIEW_SOUND,CB_VIEW_PERFORMANCE};
    static const uint8_t masks[]={0,8,4,12,2,10,6,14,1,9,3,11,5,13,7,15};
    static const char *const names[]={"C","Cadd9","Cmaj7","Cmaj9","C7","C9","Csus4","C9sus4",
        "Cm","Cm(add9)","Cm7","Cm9","Cm(maj7)","Cm(maj9)","Cm7b5","Cdim7"};
    unsigned i,on,held;
    for(i=0;i<4;i++) for(on=0;on<2;on++) for(held=0;held<2;held++) {
        uint8_t initial=(uint8_t)(on?1u<<i:0);fresh();cb_core.bank.pad[7].modifiers=initial;
        if(held) key(1u<<7);
        btn(1u<<i);assert(cb_snapshot.memory.modifiers==(initial^(1u<<i)));
        now+=399;cb_app_control(0,now);assert(cb_snapshot.view==CB_VIEW_PERFORMANCE);
        now++;cb_app_control(0,now);
        assert(cb_core.bank.pad[7].modifiers==initial && cb_snapshot.view==views[i]);
        assert(cb_snapshot.latch==(i==CB_BTN_LFO) && cb_snapshot.held_pads==(held?1u<<7:0));
        if(i==CB_BTN_ENV) assert(!cb_snapshot.sound_browser);
        now+=500;cb_app_control(0,now);btn(0);
        assert(cb_core.bank.pad[7].modifiers==initial && cb_snapshot.view==views[i]);
    }
    for(i=0;i<4;i++) {
        fresh();tap(CB_BTN_GLO);assert(cb_snapshot.view==CB_VIEW_OPTIONS);hold_button((uint8_t)i);
        assert(cb_snapshot.view==(i==CB_BTN_LFO?CB_VIEW_OPTIONS:views[i]) && !cb_core.bank.pad[7].modifiers);
    }
    /* Revert the original key even if another key gains focus during the hold. */
    fresh();btn(1u<<CB_BTN_FX);key(1u<<9);now+=400;cb_app_control(0,now);btn(0);
    assert(cb_core.selected_pad==9 && !cb_core.bank.pad[7].modifiers && !cb_core.bank.pad[9].modifiers);
    /* GLO-first shortcuts survive a continued hold and GLO-first release. */
    fresh();btn(1u<<CB_BTN_GLO);btn(buttons|(1u<<CB_BTN_LFO));assert(cb_latch);
    btn(1u<<CB_BTN_LFO);now+=500;cb_app_control(0,now);assert(cb_latch);btn(0);
    glo(CB_BTN_LFO);assert(!cb_latch);glo(CB_BTN_FX);assert(cb_snapshot.view==CB_VIEW_FX);
    tap(CB_BTN_HOME);glo(CB_BTN_SEQ);assert(cb_snapshot.view==CB_VIEW_BANKS);
    tap(CB_BTN_SEQ);assert(cb_snapshot.view==CB_VIEW_SEQ && !cb_seq_armed);
    tap(CB_BTN_REC);assert(cb_seq_armed);tap(CB_BTN_SEQ);assert(!cb_seq_armed);
    tap(CB_BTN_HOME);tap(CB_BTN_ARP);assert(cb_settings.mode==CB_MODE_ARP);
    tap(CB_BTN_ARP);assert(cb_settings.mode==CB_MODE_OFF);
    btn(1u<<CB_BTN_ARP);now+=400;cb_app_control(0,now);assert(cb_snapshot.view==CB_VIEW_ARP_PARAMS);
    turn(CB_ENC_K1,1);assert(cb_settings.arp.rate==3);btn(0);
    assert(cb_snapshot.view==CB_VIEW_PERFORMANCE && cb_settings.mode==CB_MODE_OFF);
    fresh();btn(1u<<CB_BTN_ARP);btn(buttons|(1u<<CB_BTN_OCT_MINUS)|(1u<<CB_BTN_OCT_PLUS));
    now+=500;cb_app_control(0,now);assert(cb_snapshot.view==CB_VIEW_PERFORMANCE);btn(0);
    fresh();
    for(i=0;i<16;i++) {
        char name[24];assert(cb_snapshot.memory.modifiers==masks[i]);
        assert(cb_chord_name(60,masks[i],name,sizeof name)==CB_OK && !strcmp(name,names[i]));
        turn(CB_ENC_ALGORITHM,1);
    }
    assert(!cb_snapshot.memory.modifiers);turn(CB_ENC_ALGORITHM,-1);assert(cb_snapshot.memory.modifiers==15);
    turn(CB_ENC_ALGORITHM,17);assert(!cb_snapshot.memory.modifiers);
    key(1u<<9);turn(CB_ENC_ALGORITHM,-32768);assert(!cb_snapshot.memory.modifiers);
    turn(CB_ENC_ALGORITHM,1);assert(cb_core.bank.pad[9].modifiers==8 && !cb_core.bank.pad[7].modifiers);
    tap(CB_BTN_GLO);turn(CB_ENC_ALGORITHM,1);assert(cb_core.bank.pad[9].modifiers==8);
    fresh();
    puts("ChordBoy named controls: instant toggles, exact holds/revert/focus, all views, GLO aliases, SEQ/REC/ARP and 16 qualities PASS");
}
int main(void)
{
    uint32_t i, j, largest = 0;
    named_controls();fresh();
    for (i = 0; i < 16; i++) for (j = 0; j < CB_VOICING_COUNT; j++) {
        cb_pad_memory_t m = {0};
        cb_notes_t n;
        m.modifiers = (uint8_t)i; m.voicing = (uint8_t)j;
        cb_chord_build(60, &m, 0, &n);
        if (n.count > largest) largest = n.count;
        assert(cb_chord_inversions(&m) >= n.count && cb_chord_inversions(&m) <= 5);
    }
    assert(largest == 5);
    fresh();
    assert(cb_snapshot.selected_pad == 7 && cb_snapshot.preview.count == 3 && !used);
    assert(!cb_snapshot.active && !cb_core.dirty);
    key(1u << 7); EXPECT(60,64,67);
    key(pads | (1u << 14)); EXPECT(71,74); /* Shared G remains one pitch. */
    btn(1u << CB_BTN_FX); EXPECT(-71,70);
    btn(0); assert(!used); /* Modifier release does nothing. */
    turn(CB_ENC_K1, 1); EXPECT(-70,-74,79,82,86);
    assert(cb_core.bank.pad[7].octave == 0 && cb_core.bank.pad[14].octave == 1);
    key(1u << 7); EXPECT(-79,-82,-86); /* Release by identity after octave edit. */
    key(0); EXPECT(-60,-64,-67);
    assert(cb_snapshot.selected_pad == 7 && !cb_snapshot.active);
    turn(CB_ENC_K2, 1); turn(CB_ENC_K3, -1); turn(CB_ENC_K4, 1);
    assert(!used && cb_snapshot.bank_dirty && cb_snapshot.memory.spread == 1);
    assert(cb_snapshot.memory.inversion == 2 && cb_snapshot.memory.voicing == CB_DROP2);
    turn(CB_ENC_K1, 32767); assert(cb_snapshot.memory.octave == 3);
    turn(CB_ENC_K1, -32768); assert(cb_snapshot.memory.octave == -3);
    turn(CB_ENC_K2, -32768); assert(cb_snapshot.memory.spread == 0);
    /* Upper Structure has five tones even when two pitches initially coincide. */
    fresh();
    cb_core.bank.pad[7].modifiers = CB_MOD_DOM7;
    cb_core.bank.pad[7].voicing = CB_UPPER_STRUCTURE;
    assert(cb_chord_inversions(&cb_core.bank.pad[7]) == 5);
    turn(CB_ENC_K3, -1); assert(cb_snapshot.memory.inversion == 4);
    turn(CB_ENC_K3, 1); assert(cb_snapshot.memory.inversion == 0);
    /* GLO must precede a modifier. Combos neither dirty nor toggle the bank. */
    fresh(); glo(CB_BTN_FX);
    assert(cb_snapshot.view == CB_VIEW_FX && !cb_core.dirty && !cb_core.bank.pad[7].modifiers);
    turn(CB_ENC_K1, 3); assert(fx[0] == 3 && !cb_core.dirty);
    key(1u << 7); EXPECT(60,64,67);
    tap(CB_BTN_HOME); assert(cb_snapshot.view == CB_VIEW_PERFORMANCE); /* While playing. */
    key(0); EXPECT(-60,-64,-67);
    tap(CB_BTN_GLO); assert(cb_snapshot.view == CB_VIEW_OPTIONS);
    for (i = CB_VIEW_PERFORMANCE; i <= CB_VIEW_UPDATE; i++) {
        cb_snapshot.view = (cb_view_t)i;
        tap(CB_BTN_HOME); assert(cb_snapshot.view == CB_VIEW_PERFORMANCE);
    }
    btn(1u << CB_BTN_FX); btn(buttons | (1u << CB_BTN_GLO)); btn(0);
    assert(cb_core.bank.pad[7].modifiers == CB_MOD_MINOR); /* Reverse order is a toggle. */
    /* Producer may queue the whole GLO/PRESETS gesture before consumption. */
    {
        int16_t d[CB_ENCODER_COUNT] = {0};
        cb_input_panel(0, 1u << CB_BTN_GLO, 0, now + 1);
        d[CB_ENC_PRESETS] = 1;
        cb_input_panel(0, 1u << CB_BTN_GLO, d, now + 2);
        cb_input_panel(0, 0, 0, now + 3);
        cb_app_control(32, now + 4);
        assert(browsed_engine && cb_snapshot.view == CB_VIEW_SOUND);
    }
    /* Latch retains released owners; new presses replace only released owners. */
    fresh(); glo(CB_BTN_LFO); assert(cb_snapshot.latch && !cb_core.dirty);
    key(1u << 7); EXPECT(60,64,67);
    key(0); assert(!used && !cb_snapshot.held_pads && cb_snapshot.active);
    btn(1u << CB_BTN_FX); EXPECT(-64,63); btn(0);
    key(1u << 9); EXPECT(-60,-63,-67,62,66,69);
    key(pads | (1u << 14)); EXPECT(67,71,74); /* D remains physically held. */
    key(1u << 9); assert(!used); /* Released G stays latched. */
    glo(CB_BTN_LFO); EXPECT(-67,-71,-74); /* Latch off retains physical D. */
    assert(!cb_snapshot.latch && cb_core.held == (1u << 9));
    key(0); EXPECT(-62,-66,-69);
    glo(CB_BTN_LFO); key(1u << 7); EXPECT(60,63,67);
    key(0); key(1u << 7); EXPECT(-60,-63,-67,60,63,67); /* Same-pad retrigger. */
    key(0);
    cb_settings.mode = CB_MODE_STRUM;
    cb_app_control(0, now); EXPECT(-60,-63,-67,60);
    {
        cb_bank_t bank = cb_core.bank;
        uint8_t focus = cb_core.selected_pad;
        btn((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS)); EXPECT(-60);
        now += 500; cb_app_control(32, now);
        btn(0);
        assert(!cb_latch && !cb_core.held && cb_settings.mode == CB_MODE_STRUM);
        assert(cb_core.selected_pad == focus && !memcmp(&bank, &cb_core.bank, sizeof bank));
    }
    /* The save request crosses to the main loop and captures bank + sound. */
    fresh(); turn(CB_ENC_K1, 1);
    btn(1u << CB_BTN_SAVE); now += 400;
    in_control = 1; cb_app_control(32, now); in_control = 0;
    assert(saves == 0); cb_app_service(now);
    for(i=0;i<11;i++) { now+=100; cb_app_service(now); }
    assert(saves == 4 && route_writes == 1 && saved_bank.pad[7].octave == 1 && saved_settings.sound.engine == 3);
    cb_app_service(now); assert(saves == 4); btn(0);
    assert(!strcmp(cb_snapshot.message, "SAVED"));
    /* Clean OCT cycles are exclusive; hold and modifier/knob use consume taps. */
    fresh();
    assert(cb_settings.arp.rate == 2 && cb_settings.arp.gate_percent == 70 &&
           cb_settings.arp.octaves == 1 && cb_settings.strum.interval_ms == 40);
    tap(CB_BTN_OCT_MINUS); assert(cb_snapshot.mode == CB_MODE_STRUM);
    tap(CB_BTN_OCT_MINUS); assert(cb_snapshot.mode == CB_MODE_NONE);
    key(1u << 7); assert(!used && cb_snapshot.active);
    turn(CB_ENC_K1, 1); assert(!used && cb_snapshot.memory.octave == 1);
    key(0); assert(!used);
    tap(CB_BTN_OCT_PLUS); assert(cb_snapshot.mode == CB_MODE_ARP);
    tap(CB_BTN_OCT_PLUS); assert(cb_snapshot.mode == CB_MODE_OFF);
    tap(CB_BTN_OCT_MINUS); tap(CB_BTN_OCT_MINUS); tap(CB_BTN_OCT_MINUS);
    assert(cb_snapshot.mode == CB_MODE_OFF);
    btn(1u << CB_BTN_OCT_PLUS); now += 250; btn(0);
    assert(cb_snapshot.mode == CB_MODE_OFF);
    btn(1u << CB_BTN_OCT_PLUS); now += 400; cb_app_control(0, now);
    assert(cb_snapshot.view == CB_VIEW_ARP_PARAMS); btn(0);
    assert(cb_snapshot.view == CB_VIEW_PERFORMANCE && cb_snapshot.mode == CB_MODE_OFF);
    btn(1u << CB_BTN_OCT_PLUS); btn(buttons | (1u << CB_BTN_FX)); btn(0);
    assert(cb_snapshot.mode == CB_MODE_OFF);
    fresh(); btn(1u << CB_BTN_OCT_PLUS);
    turn(CB_ENC_K1, 1); turn(CB_ENC_K2, -1); turn(CB_ENC_K3, 32767); turn(CB_ENC_K4, 32767);
    assert(cb_snapshot.arp.rate == 3 && cb_snapshot.arp.pattern == 5 &&
           cb_snapshot.arp.gate_percent == 200 && cb_snapshot.arp.octaves == 3);
    turn(CB_ENC_K3, -32768); turn(CB_ENC_K4, -32768);
    assert(cb_snapshot.arp.gate_percent == 1 && cb_snapshot.arp.octaves == 1);
    btn(0); assert(cb_snapshot.mode == CB_MODE_OFF && !cb_core.dirty);
    btn(1u << CB_BTN_OCT_MINUS);
    turn(CB_ENC_K1, 32767); turn(CB_ENC_K2, 32767); turn(CB_ENC_K3, 32767); turn(CB_ENC_K4, 1);
    assert(cb_snapshot.strum.interval_ms == 1000 && cb_snapshot.strum.direction == 2 &&
           cb_snapshot.strum.human_percent == 100 && cb_snapshot.strum.let_ring == 1);
    turn(CB_ENC_K1, -32768); turn(CB_ENC_K3, -32768); turn(CB_ENC_K4, -1);
    btn(0); assert(cb_snapshot.strum.interval_ms == 1 && !cb_snapshot.strum.human_percent &&
                   !cb_snapshot.strum.let_ring && cb_snapshot.mode == CB_MODE_OFF && !cb_core.dirty);
    /* Wheel targets newest physical pad, selects fallback, and ignores other views/GLO. */
    fresh(); tap(CB_BTN_OCT_PLUS); key(1u << 7); key(pads | (1u << 9));
    assert(cb_local_count[60] && cb_local_count[62]);
    turn(CB_ENC_SELECT, -1);
    assert(cb_snapshot.manual_pads == (1u << 9) && cb_snapshot.selected_pad == 9 && cb_local_count[69]);
    assert(cb_motion.pad[7].started && !cb_motion.pad[9].started && cb_snapshot.mode == CB_MODE_ARP);
    turn(CB_ENC_SELECT, -1); assert(cb_motion.pad[9].wheel == 3);
    turn(CB_ENC_SELECT, 1); assert(cb_motion.pad[9].wheel == 4); /* gap reversal */
    key(1u << 7); assert(cb_snapshot.selected_pad == 7 && !cb_snapshot.manual_pads && !cb_local_count[69]);
    turn(CB_ENC_SELECT, 1); assert(cb_snapshot.manual_pads == (1u << 7));
    key(0); assert(!cb_snapshot.manual_pads && !cb_local_count[60]);
    turn(CB_ENC_SELECT, 1); assert(cb_snapshot.bpm == 121);
    key(1u << 7); assert(!cb_snapshot.manual_pads && cb_motion.pad[7].started);
    cb_snapshot.view = CB_VIEW_SOUND; turn(CB_ENC_SELECT, 1);
    assert(!cb_snapshot.manual_pads); tap(CB_BTN_HOME);
    btn(1u << CB_BTN_GLO); turn(CB_ENC_SELECT, 1); assert(!cb_snapshot.manual_pads); btn(0);
    /* Physical release always stops manual ringing even with Sticky enabled. */
    fresh(); glo(CB_BTN_LFO); tap(CB_BTN_OCT_MINUS); tap(CB_BTN_OCT_MINUS);
    key(1u << 7); turn(CB_ENC_SELECT, 1); key(0);
    assert(!cb_core.held && !cb_snapshot.manual_pads && !cb_local_count[60]);
    /* Let Ring is a separate released-chord hold; dry strums build the full chord. */
    fresh(); tap(CB_BTN_OCT_MINUS); key(1u << 7); cb_app_control(4000, now);
    assert(cb_local_count[60] && cb_local_count[64] && cb_local_count[67]);
    key(0); assert(!cb_core.held && !cb_local_count[60]);
    btn(1u << CB_BTN_OCT_MINUS); turn(CB_ENC_K4, 1); btn(0);
    key(1u << 7); cb_app_control(4000, now); key(0);
    assert(cb_core.held == (1u << 7) && cb_ring_pads == (1u << 7) && cb_local_count[67]);
    key(1u << 9); assert(cb_core.held == (1u << 9) && !cb_local_count[60]); key(0);
    tap(CB_BTN_OCT_MINUS); assert(cb_snapshot.mode == CB_MODE_NONE && !cb_core.held && !cb_ring_pads);
    tap(CB_BTN_OCT_MINUS); tap(CB_BTN_OCT_MINUS); /* off -> strum, ring still on */
    key(1u << 7); cb_app_control(4000, now); key(0);
    btn(1u << CB_BTN_OCT_MINUS); turn(CB_ENC_K4, -1); btn(0);
    assert(!cb_core.held && !cb_ring_pads && !cb_local_count[60]);
    /* Manual plucks remain physical even with Let Ring on. */
    btn(1u << CB_BTN_OCT_MINUS); turn(CB_ENC_K4, 1); btn(0);
    key(1u << 7); turn(CB_ENC_SELECT, 1); key(0);
    assert(!cb_core.held && !cb_ring_pads);
    /* PANIC clears future events, preserves mode/bank/focus, and consumes both release orders. */
    fresh(); tap(CB_BTN_OCT_PLUS); key(1u << 7); turn(CB_ENC_SELECT, 1);
    btn((1u << CB_BTN_OCT_PLUS) | (1u << CB_BTN_OCT_MINUS));
    btn(1u << CB_BTN_OCT_MINUS); btn(0); used = 0;
    cb_app_control(100000, now);
    assert(!used && !cb_snapshot.active && !cb_snapshot.manual_pads && cb_snapshot.mode == CB_MODE_ARP &&
           cb_snapshot.selected_pad == 7 && !cb_core.dirty);
    key(0); key(1u << 7); assert(cb_motion.pad[7].started && !cb_motion.pad[7].manual);
    /* Maximum pad overlap and arbitrary release order always empty every claim. */
    fresh();
    for (i = 0; i < CB_PAD_COUNT; i++) {
        cb_core.bank.pad[i].voicing = CB_QUARTAL;
        key(pads | (1u << i));
    }
    for (i = 0; i < CB_PAD_COUNT; i++) key(pads & ~(1u << ((i * 7) % CB_PAD_COUNT)));
    for (i = 0; i < 128; i++) assert(!cb_local_count[i] && !cb_test_sent(i) && !live[i]);
    for (i = 0; i < CB_PAD_COUNT; i++) for (j = 0; j < 16; j++) assert(!cb_pad_claim[i][j]);
    assert(!cb_core.held);
    puts("ChordBoy performance: exact channel-1 streams, held/silent edits, identity release, "
         "combos, latch, panic, save handoff and 27-pad cleanup PASS");
    return 0;
}
