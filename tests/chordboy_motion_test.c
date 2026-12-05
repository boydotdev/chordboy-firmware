/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/chordboy/chord_core.c"
#include "../firmware/chordboy/motion.c"
static cb_motion_t motion;
static cb_core_t core;
static cb_settings_t settings;
static struct { uint32_t at; uint8_t pad, note, on, retrigger; } events[10000];
static uint32_t nevents;
static uint8_t claims[CB_PAD_COUNT][128];
static void note_on(void *ctx, cb_owner_t p, uint8_t n, uint8_t v, uint8_t r)
{
    (void)ctx; assert(v == 100 && p && p <= CB_PAD_COUNT && n < 128 && nevents < 10000);
    events[nevents].at = motion.now; events[nevents].pad = (uint8_t)(p - 1);
    events[nevents].note = n; events[nevents].on = 1; events[nevents++].retrigger = r;
    claims[p - 1][n] = 1;
}
static void note_off(void *ctx, cb_owner_t p, uint8_t n)
{
    (void)ctx; assert(claims[p - 1][n] && nevents < 10000);
    events[nevents].at = motion.now; events[nevents].pad = (uint8_t)(p - 1);
    events[nevents].note = n; events[nevents++].on = 0;
    claims[p - 1][n] = 0;
}
static void sync(void) { cb_motion_sync(&motion, &core, &settings, motion.beat, motion.running); }
static void fresh(cb_mode_t mode)
{
    cb_note_sink_t sink = {0, note_on, note_off};
    memset(claims, 0, sizeof claims); nevents = 0;
    cb_core_init(&core, 0); cb_motion_init(&motion, &sink);
    settings = (cb_settings_t){0}; settings.mode = mode;
    settings.arp = (cb_arp_t){2, CB_ARP_UP, 70, 1};
    settings.strum = (cb_strum_t){40, CB_STRUM_UP, 0, 0};
    motion.beat = 22050; motion.running = 1; sync();
}
static void press(uint8_t p) { assert(cb_core_press(&core, p, 100) == CB_OK); sync(); }
static void release(uint8_t p) { cb_core_release(&core, p); sync(); }
static void advance(uint32_t n) { while (n--) cb_motion_advance(&motion, 1); }
static uint32_t ons(uint8_t *out, uint32_t *times)
{
    uint32_t i, n = 0;
    for (i = 0; i < nevents; i++) if (events[i].on) {
        if (out) out[n] = events[i].note;
        if (times) times[n] = events[i].at;
        n++;
    }
    return n;
}
static void clean(void)
{
    uint32_t i, j;
    cb_motion_panic(&motion); cb_core_panic(&core);
    for (i = 0; i < CB_PAD_COUNT; i++) for (j = 0; j < 128; j++) assert(!claims[i][j]);
}
static void rates_patterns(void)
{
    const uint32_t periods[] = {22050,14700,11025,7350,5512,3675,2756,1837};
    const uint8_t expected[5][7] = {
        {60,64,67,60,64,67,60}, {67,64,60,67,64,60,67},
        {60,64,67,64,60,64,67}, {0}, {60,64,67,60,64,67,60}
    };
    uint32_t r, p, i, times[100]; uint8_t notes[100];
    for (r = 0; r < 8; r++) {
        fresh(CB_MODE_ARP); settings.arp.rate = (uint8_t)r; sync();
        assert(cb_motion_interval(&motion) == periods[r]); press(7);
        {
            uint32_t second = 22050u * cb_rate_num[r] * 2u / cb_rate_den[r];
            advance(second); assert(ons(notes, times) == 3);
            assert(times[0] == 0 && times[1] == periods[r] && times[2] == second);
        }
        clean();
    }
    /* Every subdivision returns exactly to an integer beat boundary at three
     * representative tempos, including denominators with sample remainders. */
    for (p = 0; p < 3; p++) for (r = 0; r < 8; r++) {
        uint32_t beats[] = {66150,22050,11025};
        uint32_t boundary = beats[p] * cb_rate_num[r];
        fresh(CB_MODE_ARP); settings.arp.rate = (uint8_t)r;
        cb_motion_sync(&motion, &core, &settings, beats[p], 1); press(7);
        advance(boundary); assert(ons(notes,times) == cb_rate_den[r] + 1u);
        assert(times[cb_rate_den[r]] == boundary); clean();
    }
    for (p = 0; p < 6; p++) {
        fresh(CB_MODE_ARP); settings.arp.pattern = (uint8_t)p; sync(); press(7);
        advance(11025 * 6); assert(ons(notes, times) == (p == CB_ARP_CHORD ? 21u : 7u));
        for (i = 0; i < (p == CB_ARP_CHORD ? 21u : 7u); i++) {
            if (p == CB_ARP_CHORD) assert(notes[i] == (i % 3 == 0 ? 60 : i % 3 == 1 ? 64 : 67));
            else if (p == CB_ARP_RANDOM) assert(notes[i] == 60 || notes[i] == 64 || notes[i] == 67);
            else assert(notes[i] == expected[p][i]);
        }
        clean();
    }
    fresh(CB_MODE_ARP); settings.arp.octaves = 3; settings.arp.pattern = CB_ARP_CHORD;
    sync(); press(7); assert(ons(notes, 0) == 9 && notes[0] == 60 && notes[8] == 91); clean();
    /* Clamp+dedup at 127, including overlapping range-expanded chords. */
    fresh(CB_MODE_ARP); settings.arp.octaves = 3; settings.arp.pattern = CB_ARP_CHORD;
    core.bank.pad[26].octave = 3; sync(); press(26);
    assert(motion.pad[26].count == 4 && motion.pad[26].notes[3] == 127); clean();
    fresh(CB_MODE_ARP); press(7); advance(7716); assert(claims[7][60]);
    advance(1); assert(!claims[7][60]); /* 70% of 11025, truncated. */
    clean();
    fresh(CB_MODE_ARP); settings.arp.gate_percent = 200; sync(); press(7);
    advance(11025); assert(claims[7][60] && claims[7][64]);
    advance(11025); assert(!claims[7][60] && claims[7][64] && claims[7][67]); clean();
    /* A beat halves at 240 BPM: keep halfway progress and scale gate remainder. */
    fresh(CB_MODE_ARP); motion.beat = 24000; sync(); press(7); advance(6000);
    cb_motion_sync(&motion, &core, &settings, 12000, 1);
    advance(2999); assert(ons(0,0) == 1); advance(1); assert(ons(0,0) == 2); clean();
    fresh(CB_MODE_ARP); motion.running = 0; sync(); press(7); advance(30000);
    assert(!nevents); motion.running = 1; /* sync sees a real stopped->running edge below */
    motion.running = 0; cb_motion_sync(&motion, &core, &settings, 22050, 1);
    assert(ons(0,0) == 1); clean();
    /* uint32 scheduling wrap does not lose gates or ordering. */
    fresh(CB_MODE_ARP); motion.now = UINT32_MAX - 100; press(7);
    advance(11025); assert(ons(0,0) == 2 && !claims[7][60]); clean();
}
static void strums(void)
{
    uint8_t d, notes[100]; uint32_t times[100], i, n;
    for (d = 0; d < 3; d++) {
        fresh(CB_MODE_STRUM); settings.strum.direction = d; sync(); press(7);
        advance(3528); assert(ons(notes,times) == 3);
        assert(times[0] == 0 && times[1] == 1764 && times[2] == 3528);
        assert(notes[0] == (d == CB_STRUM_DOWN ? 67 : 60));
        assert(claims[7][d == CB_STRUM_DOWN ? 60 : 67]);
        assert(claims[7][60] && claims[7][64] && claims[7][67]); release(7); press(7); advance(3528);
        assert(ons(notes,0) == 6);
        assert(notes[3] == (d == CB_STRUM_UP ? 60 : 67)); clean();
    }
    fresh(CB_MODE_STRUM); settings.strum.direction = CB_STRUM_ALTERNATE; sync(); press(7);
    assert(events[nevents-1].note == 60);
    settings.strum.interval_ms = 45; sync(); assert(events[nevents-1].note == 67);
    settings.strum.interval_ms = 50; sync(); assert(events[nevents-1].note == 60); clean();
    fresh(CB_MODE_STRUM); settings.strum.let_ring = 1; sync(); press(7); advance(3528);
    assert(claims[7][60] && claims[7][64] && claims[7][67]);
    /* An edit restarts a completed finite sweep and releases its old claims. */
    settings.strum.interval_ms = 80; sync(); assert(ons(0,0) == 4 && !claims[7][64]);
    advance(7056); assert(ons(0,0) == 6); clean();
    fresh(CB_MODE_STRUM); motion.beat = 44100; sync(); press(7); advance(7056);
    assert(ons(notes,times) == 3 && times[1] == 3528 && times[2] == 7056); clean();
    for (i = 0; i < 200; i++) {
        fresh(CB_MODE_STRUM); motion.random += i * 73; settings.strum.human_percent = 100;
        settings.strum.let_ring = 1; sync(); press(7); advance(7056);
        n = ons(notes,times); assert(n == 3);
        assert(notes[0] == 60 && notes[1] == 64 && notes[2] == 67);
        assert(times[1] - times[0] >= 1 && times[1] - times[0] <= 3528);
        assert(times[2] - times[1] >= 1 && times[2] - times[1] <= 3528); clean();
    }
}
static void wheel(void)
{
    uint8_t notes[100]; uint32_t before;
    fresh(CB_MODE_NONE); press(7); assert(!nevents);
    cb_motion_wheel(&motion,7,1); assert(ons(notes,0) == 1 && notes[0] == 60);
    cb_motion_wheel(&motion,7,1); assert(ons(0,0) == 1); /* gap */
    cb_motion_wheel(&motion,7,-1); assert(ons(0,0) == 2 && events[nevents-1].retrigger);
    cb_motion_wheel(&motion,7,4); assert(ons(notes,0) == 4 && notes[2] == 64 && notes[3] == 67);
    cb_motion_wheel(&motion,7,32767); assert(motion.pad[7].wheel == 5 && ons(0,0) == 4);
    cb_motion_wheel(&motion,7,-1); assert(ons(notes,0) == 5 && notes[4] == 67);
    cb_motion_wheel(&motion,7,-32768); assert(motion.pad[7].wheel == -1 && ons(0,0) == 7);
    cb_motion_wheel(&motion,7,1); assert(ons(notes,0) == 8 && notes[7] == 60);
    assert(claims[7][60] && claims[7][64] && claims[7][67]);
    /* NONE edits stay silent, including after manual ownership exists. */
    before = nevents; cb_core_toggle(&core,7,1); sync(); assert(nevents == before);
    release(7); assert(!claims[7][60] && !claims[7][64] && !claims[7][67]);
    press(7); cb_motion_wheel(&motion,7,-1); assert(events[nevents-1].note == 67); clean();
    /* One-note string still has both silent edge stops. */
    fresh(CB_MODE_NONE); cb_core_set_bare(&core,1); press(7);
    cb_motion_wheel(&motion,7,-1); cb_motion_wheel(&motion,7,-1);
    assert(motion.pad[7].wheel == -1 && ons(0,0) == 1);
    cb_motion_wheel(&motion,7,1); assert(ons(0,0) == 2);
    cb_motion_wheel(&motion,7,1); assert(motion.pad[7].wheel == 1);
    cb_motion_wheel(&motion,7,-1); assert(ons(0,0) == 3); clean();
    fresh(CB_MODE_ARP); press(7); press(9);
    assert(cb_motion_target(&core,(1u<<7)|(1u<<9)) == 9);
    assert(cb_motion_target(&core,1u<<7) == 7);
    cb_motion_wheel(&motion,9,-1); before = ons(0,0); advance(11025);
    assert(ons(0,0) == before + 1 && claims[9][69] && !claims[9][66]);
    settings.arp.pattern = CB_ARP_DOWN; sync(); assert(motion.pad[9].manual);
    release(9); press(9); assert(!motion.pad[9].manual && claims[9][69]); clean();
}
static void voices(void)
{
    /* PATCHBOY voice source: chord rank, arp octave copies keep their tone's rank. */
    fresh(CB_MODE_ARP); settings.arp.octaves = 3; sync();
    assert(cb_core_toggle(&core,7,CB_MOD_MAJ7) == CB_OK); press(7); /* C4 E4 G4 B4 */
    assert(motion.pad[7].chord.count == 4);
    assert(cb_motion_voice(&motion,8,60) == 0 && cb_motion_voice(&motion,8,64) == 1);
    assert(cb_motion_voice(&motion,8,67) == 2 && cb_motion_voice(&motion,8,71) == 3);
    assert(cb_motion_voice(&motion,8,76) == 1 && cb_motion_voice(&motion,8,95) == 3);
    assert(cb_motion_voice(&motion,8,62) == 1 && cb_motion_voice(&motion,8,127) == 3);
    assert(cb_motion_voice(&motion,8,40) == 0 && cb_motion_voice(&motion,9,60) == 0);
    assert(!cb_motion_voice(&motion,0,60) && !cb_motion_voice(&motion,28,60) && !cb_motion_voice(0,8,60));
    clean();
}
int main(void)
{
    rates_patterns(); strums(); wheel(); voices();
    puts("ChordBoy motion: rates, six patterns, gate/range, tempo/clock, finite strums, humanize, wheel gaps/stops/retriggers, ownership, panic and PATCHBOY voice ranks PASS");
    return 0;
}
