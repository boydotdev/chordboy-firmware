/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* MIDI Out MATRIX inside the composed app: Options entry, PATCHBOY seed, ROUTING editor,
 * fan-out/merge on real pad chords, SAVE persistence and reload. */
#define main performance_main
#include "chordboy_performance_test.c"
#undef main
static uint32_t on_ch(uint8_t ch)
{
    uint32_t i, n = 0;
    for (i = 0; i < used; i++) n += stream[i].status == (0x90 | ch);
    return n;
}
static uint32_t off_ch(uint8_t ch)
{
    uint32_t i, n = 0;
    for (i = 0; i < used; i++) n += stream[i].status == (0x80 | ch);
    return n;
}
static void to_option(uint8_t index)
{
    while (cb_snapshot.option_index != index) turn(CB_ENC_SELECT, 1);
}
int main(void)
{
    uint32_t c;
    fresh(); route_length = 0;
    /* Boot without a saved matrix: PATCHBOY layout is the starting point. */
    for (c = 0; c < CB_ROUTE_COUNT; c++)
        assert(cb_settings.route[c].channel == c && cb_settings.route[c].voices == (1u << c));
    tap(CB_BTN_GLO); assert(cb_snapshot.view == CB_VIEW_OPTIONS);
    to_option(CB_OPT_MIDI_OUT);
    turn(CB_ENC_K1, 2); assert(cb_settings.midi_out == CB_MIDI_OUT_MATRIX);
    turn(CB_ENC_K1, 5); assert(cb_settings.midi_out == CB_MIDI_OUT_MATRIX); /* clamps */
    to_option(CB_OPT_MIDI_CHANNEL);
    turn(CB_ENC_K1, 3); assert(cb_settings.midi_channel == 0); /* channel lives in ROUTING */
    tap(CB_BTN_OCT_PLUS); assert(cb_snapshot.view == CB_VIEW_ROUTING);
    /* D1: voices 1+2 on ch 3. D2: off. D3: all voices on ch 10. */
    turn(CB_ENC_K1, 2); assert(cb_settings.route[0].channel == 2);
    turn(CB_ENC_K2, 1); turn(CB_ENC_K3, 1);
    assert(cb_settings.route[0].voices == 0x03 && cb_snapshot.route_cursor == 1);
    turn(CB_ENC_SELECT, 1); turn(CB_ENC_K3, 1); /* cursor still voice 2: D2 had voice 2 → off */
    assert(cb_settings.route[1].voices == 0x00);
    turn(CB_ENC_SELECT, 1);
    turn(CB_ENC_K1, 7); assert(cb_settings.route[2].channel == 9);
    for (c = 0; c < CB_MAX_NOTES; c++) {
        while (cb_snapshot.route_cursor != c) turn(CB_ENC_K2, 1);
        if (!(cb_settings.route[2].voices & (1u << c))) turn(CB_ENC_K3, -1);
    }
    assert(cb_settings.route[2].voices == 0xFF && cb_snapshot.settings_dirty);
    for (c = 3; c < CB_ROUTE_COUNT; c++) cb_settings.route[c].voices = 0;
    cb_output_globals(&cb_settings);
    /* A major-seventh chord on pad 7 (C E G B): 4 voices. */
    tap(CB_BTN_HOME); used = 0;
    assert(cb_core_toggle(&cb_core, 7, CB_MOD_MAJ7) == CB_OK);
    used = 0; key(1u << 7);
    assert(on_ch(2) == 2 && on_ch(9) == 4 && on_ch(0) == 0 && on_ch(1) == 0 && used == 6);
    key(0); assert(off_ch(2) == 2 && off_ch(9) == 4);
    /* SAVE hold persists the matrix with the session; a reboot reloads it. */
    btn(1u << CB_BTN_SAVE); now += cb_settings.hold_ms; cb_app_control(32, now);
    for (c = 0; c < 40; c++) { now += 100; cb_app_service(now); }
    btn(0); assert(route_writes >= 1 && !strcmp(cb_snapshot.message, "SAVED"));
    {
        cb_route_t saved[CB_ROUTE_COUNT];
        memcpy(saved, cb_settings.route, sizeof saved);
        fresh();
        assert(!memcmp(saved, cb_settings.route, sizeof saved));
    }
    puts("ChordBoy routing app: PATCHBOY seed, MATRIX option, ROUTING editor (dest/channel/voice), "
         "fan-out and merge on pad chords, SAVE persistence and reload PASS");
    return 0;
}
