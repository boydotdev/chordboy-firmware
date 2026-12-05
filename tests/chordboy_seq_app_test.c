/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Sequencer inside the composed app: controls, transport, ownership with live keys,
 * live/step recording, autosave/reload and the bank load/store/undo contract. */
#define main performance_main
#include "chordboy_performance_test.c"
#undef main
#define STEP16 5513u /* 1/16 at 120 BPM: 22050/4 frames, rounded up */
static void run(uint32_t frames)
{
    while (frames) {
        uint32_t n = frames > 128u ? 128u : frames;
        now += 3; in_control = 1; cb_app_control(n, now); in_control = 0; frames -= n;
    }
}
/* Every key/tap/service call also advances the clock; resync on a step boundary. */
static void until(uint8_t pos)
{
    unsigned guard = 0;
    while (cb_seq_player.pos != pos) { run(32); assert(++guard < 4000); }
}
static void service(void)
{
    unsigned i;
    for (i = 0; i < 40; i++) { now += 100; cb_app_control(32, now); cb_app_service(now); }
}
static uint8_t holds(uint8_t pad) { return !!(cb_core.held & (1u << pad)); }
int main(void)
{
    cb_seq_t stored[CB_SEQ_RECORDS];
    uint8_t selected;
    fresh(); seq_length = 0;
    assert(cb_seqs[0].length == 16 && cb_seq_empty(&cb_seqs[0]));
    /* PLAY with nothing recorded explains itself and stays stopped. */
    tap(CB_BTN_PLAY); assert(!cb_seq_player.playing && strstr(cb_snapshot.message, "EMPTY"));
    /* REC opens SEQUENCE armed; keys write steps, OCT+ ties, OCT- rests. */
    tap(CB_BTN_REC); assert(cb_snapshot.view == CB_VIEW_SEQ && cb_snapshot.seq_armed);
    key(1u << 7); key(0); tap(CB_BTN_OCT_PLUS); key(1u << 9); key(0); tap(CB_BTN_OCT_MINUS);
    assert(cb_seqs[0].step[0] == 7 && cb_seqs[0].step[1] == CB_SEQ_TIE && cb_seqs[0].step[2] == 9 &&
           cb_seqs[0].step[3] == CB_SEQ_REST && cb_seq_cursor == 4 && cb_seq_dirty);
    assert(cb_settings.mode == CB_MODE_OFF); /* OCT taps here never toggle ARP/STRUM */
    turn(CB_ENC_K1, -12); assert(cb_seqs[0].length == 4 && cb_seq_cursor == 3);
    turn(CB_ENC_SELECT, 2); assert(cb_seq_cursor == 1);
    turn(CB_ENC_K2, -1); assert(cb_seqs[0].rate == CB_SEQ_RATE_8);
    turn(CB_ENC_K2, 1); assert(cb_seqs[0].rate == CB_SEQ_RATE_16);
    assert(!strcmp(cb_snapshot.seq_cursor_name, "TIE"));
    tap(CB_BTN_REC); assert(!cb_seq_armed);
    /* PLAY: MIDI Start on internal clock; step 1 presses key 7 through the core. */
    selected = cb_core.selected_pad;
    tap(CB_BTN_PLAY); assert(cb_seq_player.playing && transport[1] == 1 && holds(7));
    run(STEP16); assert(cb_seq_player.pos == 1 && holds(7));                 /* tie */
    run(STEP16); assert(cb_seq_player.pos == 2 && !holds(7) && holds(9));    /* next chord */
    run(STEP16); assert(cb_seq_player.pos == 3 && !cb_core.held);            /* rest */
    run(STEP16); assert(cb_seq_player.pos == 0 && holds(7));                 /* loop */
    assert(cb_core.selected_pad == selected);
    /* The home screen follows the sequencer's sounding chord, not the selected key. */
    { cb_screen_t s; char name[24];
      assert(selected != 7); cb_app_screen(&s);
      assert(cb_chord_name(CB_PAD_ROOT + 7, cb_core.bank.pad[7].modifiers, name, sizeof name) == CB_OK);
      assert(s.physical_root == CB_PAD_ROOT + 7 && !strcmp(s.chord_name, name) && s.preview.count && s.active);
      run(STEP16); run(STEP16); cb_app_screen(&s); assert(cb_seq_player.pos == 2 && s.physical_root == CB_PAD_ROOT + 9);
      run(STEP16); cb_app_screen(&s); assert(cb_seq_player.pos == 3 && s.physical_root == CB_PAD_ROOT + selected); /* rest */
      run(STEP16); assert(cb_seq_player.pos == 0 && holds(7));
      /* A live key wins while it is held. */
      key(1u << 3); cb_app_screen(&s); assert(holds(3) && holds(7) && s.physical_root == CB_PAD_ROOT + 3);
      key(0); assert(!holds(3) && holds(7)); }
    /* Live keys play along; releasing one the sequencer also holds waits for its step. */
    key(1u << 3); assert(holds(3) && holds(7)); key(0); assert(!holds(3) && holds(7));
    key(1u << 7); key(0); assert(holds(7));
    /* No autosave and no bank load while playing. */
    service(); assert(!seq_writes);
    hold_button(CB_BTN_SEL); tap(CB_BTN_PLAY); /* in BANKS, PLAY means LOAD */
    assert(cb_seq_player.playing && !cb_bank_request && strstr(cb_snapshot.message, "STOP THE SEQUENCE"));
    tap(CB_BTN_HOME);
    /* Live recording: armed while playing, a key early in a step lands on that step. */
    tap(CB_BTN_REC); assert(cb_seq_armed && cb_seq_player.playing);
    until(1); run(1000); assert(cb_seq_player.pos == 1);
    key(1u << 11); assert(cb_seqs[0].step[1] == 11 && cb_seq_player.sounding == 11 && !holds(7));
    run(STEP16); assert(cb_seq_player.pos == 2 && cb_seqs[0].step[2] == CB_SEQ_TIE && holds(11));
    key(0); assert(holds(11)); /* still the sequencer's until the next step */
    run(STEP16); assert(cb_seq_player.pos == 3 && !holds(11) && cb_seqs[0].step[3] == CB_SEQ_REST);
    /* PANIC (both OCT) stops everything and sends MIDI Stop. */
    btn((1u << CB_BTN_OCT_MINUS) | (1u << CB_BTN_OCT_PLUS)); btn(0);
    assert(!cb_seq_player.playing && !cb_core.held && transport[0] == 1);
    /* Autosave once quiet, then reload on boot. */
    tap(CB_BTN_HOME); service(); assert(seq_writes && !cb_seq_dirty);
    memcpy(stored, cb_seqs, sizeof stored);
    fresh(); assert(!memcmp(stored, cb_seqs, sizeof stored));
    /* PLAY / stop round trip releases everything. */
    tap(CB_BTN_PLAY); assert(cb_seq_player.playing && holds(7));
    tap(CB_BTN_PLAY); assert(!cb_seq_player.playing && !cb_core.held && transport[0] == 2);
    /* Banks: STORE copies the sequence to the slot; a factory LOAD brings none; UNDO restores. */
    hold_button(CB_BTN_SEL); turn(CB_ENC_SELECT, CB_FACTORY_COUNT); /* USER 01 */
    btn(1u << CB_BTN_SAVE); now += cb_settings.hold_ms; cb_app_control(32, now); btn(0);
    service(); assert(!memcmp(&cb_seqs[1], &cb_seqs[0], sizeof cb_seqs[0]));
    turn(CB_ENC_SELECT, -(int16_t)CB_FACTORY_COUNT); tap(CB_BTN_PLAY); service();
    assert(cb_seq_empty(&cb_seqs[0]) && !memcmp(&cb_seq_undo, &stored[0], sizeof cb_seq_undo));
    tap(CB_BTN_ARP); assert(!memcmp(&cb_seqs[0], &stored[0], sizeof cb_seqs[0]));
    /* Loading USER 01 brings its sequence back after the factory load. */
    tap(CB_BTN_PLAY); service(); assert(cb_seq_empty(&cb_seqs[0]));
    turn(CB_ENC_SELECT, CB_FACTORY_COUNT); tap(CB_BTN_PLAY); service();
    assert(!memcmp(&cb_seqs[0], &stored[0], sizeof cb_seqs[0]));
    /* Clearing: two REC holds within three seconds. */
    tap(CB_BTN_HOME); tap(CB_BTN_REC);
    btn(1u << CB_BTN_REC); now += cb_settings.hold_ms; cb_app_control(32, now); btn(0);
    assert(cb_snapshot.seq_clear_armed && !cb_seq_empty(&cb_seqs[0]));
    btn(1u << CB_BTN_REC); now += cb_settings.hold_ms; cb_app_control(32, now); btn(0);
    assert(cb_seq_empty(&cb_seqs[0]) && cb_seqs[0].length == 4);
    tap(CB_BTN_HOME); assert(!cb_seq_armed && cb_snapshot.view == CB_VIEW_PERFORMANCE);
    puts("ChordBoy sequencer app: step edit, length/rate/cursor, internal Start/Stop, tie/rest/loop through "
         "the core, play-along ownership, live snap/tie recording, panic, save guard, autosave/reload, "
         "bank store/load/undo and clear PASS");
    return 0;
}
