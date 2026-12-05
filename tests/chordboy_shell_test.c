/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#define main chordboy_capture_main
#include "../web/emu/chordboy_web.c"
#undef main
static uint8_t host_notes[128];
static uint32_t host_ons, host_offs;
static uint32_t host_cleanup[16][3];
static void host_usb_read(void)
{
    cb_midi_drain();
    while (mo_r != mo_w) {
        uint32_t p = midi_out_q[mo_r++ % MQ];
        uint8_t st = (uint8_t)(p >> 8), n = (uint8_t)(p >> 16) & 127;
        if ((st & 0xF0) == 0xB0 && (n == 64 || n == 123 || n == 120))
            host_cleanup[st & 15][n == 64 ? 0 : n == 123 ? 1 : 2]++;
        if (st == 0x90) { host_notes[n] = 1; host_ons++; }
        if (st == 0x80) { host_notes[n] = 0; host_offs++; }
        if (st == 0xB0 && (n == 120 || n == 123)) memset(host_notes, 0, sizeof host_notes);
    }
}
static void host_usb_flush(void)
{
    while (cb_midi_r != cb_midi_w || mo_r != mo_w) host_usb_read();
}
static int cb_test_sent(unsigned n)
{
    unsigned v;
    for (v = 0; v < 16; v++) if (cb_send_count[v][n]) return 1;
    return 0;
}
static void performance_polyphony(void)
{
    uint32_t engine, i, j, count, logical;
    cb_note_sink_t sink = cb_output_sink();
    usb.config = 1;
    cb_app_panic(); host_usb_flush();
    /* All browsable engines: three largest chords exceed their local caps. */
    for (engine = 0; engine < sizeof CB_ENGINES; engine++) {
        cb_platform_browse(1, 1);
        web_render(1024);
        for (i = 0; i < 3; i++) {
            cb_core.bank.pad[i].voicing = CB_QUARTAL;
            cb_core.bank.pad[i].spread = 3;
        }
        web_keys(7); web_render(256); host_usb_flush();
        count = logical = 0;
        for (i = 0; i < NVOICE; i++) count += !!trk[0].v[i].gate;
        for (i = 0; i < 128; i++) logical += !!cb_local_count[i];
        assert(logical == 15 && count == trk_nvoice(&trk[0]));
        printf("Polyphony %s: %u local / %u logical pitches\n", ENGINES[trk[0].engine]->name, count, logical);
        assert(trk_nvoice(&trk[0]) <= NVOICE);
        for (i = 0; i < 3; i++) assert(cb_core.owned[i].count == 5);
        /* Release a stolen owner's chord, then the others: no ownership survives. */
        web_keys(6); web_render(128); host_usb_flush();
        web_keys(2); web_render(128); host_usb_flush();
        web_keys(0); web_render(128); host_usb_flush();
        for (i = 0; i < NVOICE; i++) assert(!trk[0].v[i].gate);
        for (i = 0; i < 128; i++) assert(!cb_local_count[i] && !cb_test_sent(i) && !host_notes[i]);
        for (i = 0; i < CB_PAD_COUNT; i++)
            for (j = 0; j < 16; j++) assert(!cb_pad_claim[i][j]);
    }
    /* App panic must retain core claims long enough to emit every pad off. */
    web_keys(7); web_render(128); host_usb_flush();
    i = host_offs;
    cb_app_panic(); host_usb_flush();
    assert(host_offs == i + 15 && !cb_core.held);
    web_keys(0); web_render(128);
    {
        cb_settings_t capture = cb_settings, restored;
        uint8_t record[CB_SETTINGS_SIZE];
        int16_t values[4];
        cb_platform_fx_edit(0, 32767); cb_platform_fx_values(values);
        assert(values[0] == TP[P_DIST].max);
        cb_platform_fx_edit(0, -32768); cb_platform_fx_values(values);
        assert(values[0] == TP[P_DIST].min);
        cb_platform_fx_edit(0,1); cb_platform_fx_edit(2,1);
        trk[0].p[P_ATK] = trk[0].p[P_ATK]==TP[P_ATK].min ? TP[P_ATK].max : TP[P_ATK].min;
        cb_platform_fx_values(values);
        cb_platform_capture(&capture);
        assert(capture.sound.param_count == P_COUNT && P_COUNT <= CB_SOUND_PARAM_CAP);
        assert(capture.global_count == G_COUNT && G_COUNT <= CB_GLOBAL_PARAM_CAP);
        assert(capture.sound.param[P_DIST] == values[0]);
        assert(cb_settings_encode(&capture,record,sizeof record)==CB_OK);
        assert(cb_settings_decode(&restored,record,sizeof record)==CB_OK);
        for(i=0;i<P_COUNT;i++) assert(restored.sound.param[i]==capture.sound.param[i]);
        for(i=0;i<G_COUNT;i++) assert(restored.global[i]==song.g[i]);
        /* Device-specific descriptor validation precedes durable restore. */
        cb_put16(record+36+2*P_ATK,(uint16_t)(TP[P_ATK].max+1));
        cb_put32(record+356,cb_record_crc(record,356));
        assert(cb_settings_decode(&restored,record,sizeof record)==CB_INVALID);
        assert(cb_settings_encode(&capture,record,sizeof record)==CB_OK);
        record[30]=255; cb_put32(record+356,cb_record_crc(record,356));
        assert(cb_settings_decode(&restored,record,sizeof record)==CB_INVALID);
    }
    /* A full 128-pitch burst and panic must survive the 64-packet USB ring. */
    host_ons = host_offs = 0;
    for (i = 0; i < 128; i++) sink.on(0, 1, (uint8_t)i, 100, 0);
    host_usb_flush(); assert(host_ons == 128);
    for (i = 0; i < 128; i++) assert(host_notes[i]);
    cb_app_panic(); host_usb_flush(); assert(host_offs == 128);
    for (i = 0; i < 128; i++) assert(!host_notes[i] && !cb_local_count[i]);
    /* A configured USB endpoint with no MIDI reader must not silence a held
     * pad. Internal 120 BPM clock alone used to panic every ~6.6 seconds. */
    web_keys(1u << 7); web_render(128); host_usb_flush();
    {
        uint32_t notice = cb_snapshot.notice_id;
        for (i = 0; i < FS * 20u; i += 1024) web_render(1024);
        assert(fm1_in.notes == (1u << 7) && cb_core.held == (1u << 7));
        assert(cb_snapshot.notice_id == notice && !cb_overflow);
        assert(cb_local_count[cb_core.owned[7].note[0]]);
        assert(mo_w - mo_r == MQ && cb_midi_w == cb_midi_r);
    }
    host_usb_flush();
    /* Musical congestion can still overflow the bounded spool. Recover the
     * downstream stream on all channels without touching local ownership. */
    memset(host_cleanup, 0, sizeof host_cleanup);
    j = cb_snapshot.notice_id;
    for (i = 0; i < 400; i++) {
        cb_platform_midi((uint8_t)((i & 1 ? 0x80 : 0x90) | (i / 2 % 16)), 100, i & 1 ? 0 : 100);
        cb_midi_drain();
    }
    assert(!cb_overflow && cb_core.held == (1u << 7));
    cb_app_control(32, fm1_ms);
    assert(cb_snapshot.notice_id == j && cb_core.held == (1u << 7));
    host_usb_flush();
    for (i = 0; i < 16; i++)
        for (j = 0; j < 3; j++) assert(host_cleanup[i][j]);
    assert(cb_local_count[cb_core.owned[7].note[0]]);
    web_keys(0); web_render(128); host_usb_flush();
    for (i = 0; i < 128; i++) assert(!cb_local_count[i] && !host_notes[i]);
    usb.config = 0;
}
int main(void)
{
    uint32_t i, j;
    int64_t energy = 0;
    web_boot();
    /* Learned panel permutations/signs feed labels, not matrix ids. */
    panel.btn[0] = 3;
    panel.btn[1] = 2;
    panel.dir[EN_K1] = -1;
    fm1_in.buttons = 1u << 3;
    host_detents[panel.enc[EN_K1]] = 2;
    cb_panel_poll();
    {
        cb_event_t e;
        assert(cb_input_take(&e) && e.kind == CB_EV_BUTTON_DOWN && e.id == CB_BTN_FX);
        assert(cb_input_take(&e) && e.kind == CB_EV_ENCODER && e.id == CB_ENC_K1 && e.delta == -2);
    }
    panel = PANEL_DEFAULT;
    fm1_in.buttons = 0;
    cb_input_reset();
    assert(trk[0].engine == 0 && trk[0].preset == 1);
    assert(!strcmp((const char *)CHORDBOY_ID, "FM-1_938"));
    assert(STR1[0] == 18 && STR2[0] == 28);
    assert(DEV_DESC_PLAIN[8] == 0x09 && DEV_DESC_PLAIN[9] == 0x12);
    web_midi(0x90, 60, 100);
    web_render(4096);
    for (i = 0; i < 4096; i++)
        energy += (int32_t)(fabsf(host_l[i]) * 32768);
    assert(energy > 0);
    for (i = 1; i < NPART; i++)
        for (j = 0; j < NVOICE; j++)
            assert(!trk[i].v[j].active);
    web_midi(0x80, 60, 0);
    web_render(128);
    for (i = 0; i < NVOICE; i++)
        assert(!trk[0].v[i].gate);
    for (i = 0; i < sizeof CB_ENGINES; i++) {
        cb_platform_browse(1, 1);
        web_midi(0x90, 60, 100);
        web_render(4096);
        web_midi(0x80, 60, 0);
        web_render(256);
        assert(trk[0].p[P_VOICE] == V_POLY && trk[0].p[P_AMODE] == 0);
        assert(!ENGINES[trk[0].eng_req]->npresets || !ENGINES[trk[0].eng_req]->presets[trk[0].preset].mono);
    }
    /* The linked portable core now plays real pads through the same sink. */
    web_keys(1u << 7);
    web_render(1024);
    assert(cb_core.held == (1u << 7));
    assert(cb_local_count[60] && cb_local_count[64] && cb_local_count[67]);
    web_keys(0);
    web_render(128);
    assert(!cb_core.held && !cb_local_count[60]);
    /* More than four new notes arriving during a sound fade stay complete. */
    cb_app_panic();
    cb_platform_browse(1, 0);
    {
        cb_note_sink_t sink = cb_output_sink();
        for (i = 60; i < 68; i++)
            sink.on(0, 1, (uint8_t)i, 100, 0);
    }
    web_render(512);
    for (i = 60; i < 68; i++) {
        uint32_t found = 0;
        for (j = 0; j < NVOICE; j++)
            found += trk[0].v[j].gate && trk[0].v[j].note == i;
        assert(found == 1);
    }
    cb_app_panic();
    performance_polyphony();
    song.g[G_CLOCK] = 1;
    web_render(128);
    assert(!song.playing);
    midi_enqueue(0x0F | 0xFA00, 1);
    web_render(128);
    assert(song.playing);
    for (i = 0; i < 30; i++) {
        midi_enqueue(0x0F | 0xF800, 1);
        web_render(920);
    }
    assert(song.g[G_BPM] >= 118 && song.g[G_BPM] <= 122);
    assert(midi_clock.rendered > 0);
    web_render(4096);
    for (i = 0; i < 7; i++)
        web_render(4096);
    assert(!song.playing);
    /* Motion consumes MIDI-clock advancement, not free-running audio frames. */
    cb_app_panic(); web_keys(0); web_render(128);
    cb_core.bank.pad[7] = (cb_pad_memory_t){0};
    cb_settings.mode = CB_MODE_ARP;
    cb_settings.arp = (cb_arp_t){2, CB_ARP_UP, 70, 1};
    web_midi(0xFA, 0, 0); web_render(128);
    web_keys(1u << 7); web_render(128);
    assert(cb_motion.pad[7].started && cb_local_count[60] && !cb_local_count[64]);
    {
        uint32_t paused_at = cb_motion.now;
        web_render(4096); web_render(4096);
        assert(cb_motion.now == paused_at && cb_motion.pad[7].step == 1);
    }
    for (i = 0; i < 24; i++) { web_midi(0xF8, 0, 0); web_render(920); }
    assert(cb_motion.pad[7].step >= 2 && cb_clock_beat_samples() >= 21000 && cb_clock_beat_samples() <= 23000);
    for (i = 0; i < 7; i++) web_render(4096);
    assert(!song.playing && !cb_core.held && !cb_motion.pad[7].held && !cb_local_count[60]);
    assert(cb_settings.mode == CB_MODE_ARP);
    web_keys(0); web_render(128);
    puts("ChordBoy shell: DSP, single part, all engines, USB identity, "
         "clock/loss, max chords/voice stealing, USB burst/panic/overflow PASS");
    return 0;
}
