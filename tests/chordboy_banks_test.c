/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#define main performance_main
#include "chordboy_performance_test.c"
#undef main
static void quiet_service(void) {
    unsigned i;for(i=0;i<36;i++) { now+=100;cb_app_control(32,now);cb_app_service(now); }
    cb_app_control(32,now);
}
static void held_save(void) {
    btn(1u<<CB_BTN_SAVE);now+=cb_settings.hold_ms;cb_app_control(32,now);btn(0);
}
static void factory_checks(void) {
    unsigned b,k,j;cb_bank_t bank,round;uint8_t wire[CB_BANK_ENCODED_SIZE];
    for(b=0;b<CB_FACTORY_COUNT;b++) {
        unsigned styles=0;
        assert(strlen(cb_factory_names[b])<=16);
        assert(cb_bank_deserialize(&bank,cb_factory_payload[b],CB_BANK_ENCODED_SIZE)==CB_OK);
        assert(cb_bank_validate(&bank)==CB_OK && cb_bank_serialize(&bank,wire,sizeof wire)==CB_OK);
        assert(!memcmp(wire,cb_factory_payload[b],sizeof wire));
        assert(cb_bank_deserialize(&round,wire,sizeof wire)==CB_OK && !memcmp(&bank,&round,sizeof bank));
        for(k=0;k<CB_PAD_COUNT;k++) {
            cb_notes_t n;styles|=1u<<bank.pad[k].voicing;
            assert(bank.pad[k].modifiers); /* no unassigned default triads */
            assert(cb_chord_build((uint8_t)(53+k),&bank.pad[k],0,&n)==CB_OK);
            assert(n.count>=3 && n.note[0]>=50 && n.note[n.count-1]<=86);
            for(j=1;j<n.count;j++) assert(n.note[j]-n.note[j-1]>2 || n.note[j-1]>=55);
        }
        j=0;for(k=0;k<8;k++) j+=!!(styles&(1u<<k));assert(j>=4);
    }
}
int main(void) {
    cb_bank_t fresh_bank,autumn,previous;cb_bank_origin_t origin;
    unsigned i;factory_checks();fresh();fresh_bank=cb_core.bank;
    assert(!cb_library.origin.name[0] && !cb_snapshot.bank_modified);
    hold_button(CB_BTN_SEL);assert(cb_snapshot.view==CB_VIEW_BANKS && cb_snapshot.bank_factory);
    key(1u<<7);tap(CB_BTN_PLAY);assert(!cb_bank_request && !memcmp(&fresh_bank,&cb_core.bank,sizeof fresh_bank));
    assert(strstr(cb_snapshot.message,"RELEASE"));key(0);
    tap(CB_BTN_PLAY);quiet_service();autumn=cb_core.bank;
    assert(memcmp(&fresh_bank,&autumn,sizeof autumn) && cb_library.has_undo);
    assert(!strcmp(cb_snapshot.bank_origin,"AUTUMN LEAVES") && !cb_snapshot.bank_modified);
    assert(!cb_core.dirty); /* normal quiet-save path ran */
    tap(CB_BTN_HOME);turn(CB_ENC_K1,1);assert(cb_snapshot.bank_modified);
    turn(CB_ENC_K1,-1);assert(!cb_snapshot.bank_modified); /* exact content, not the dirty flag */
    hold_button(CB_BTN_SEL);key(1u<<7);tap(CB_BTN_ARP);assert(cb_library.has_undo && !memcmp(&autumn,&cb_core.bank,sizeof autumn));
    key(0);tap(CB_BTN_ARP);assert(!cb_library.has_undo && !memcmp(&fresh_bank,&cb_core.bank,sizeof fresh_bank));
    tap(CB_BTN_PLAY);quiet_service();assert(!memcmp(&autumn,&cb_core.bank,sizeof autumn));
    /* Store is main-loop only and a second hold is required to overwrite. */
    turn(CB_ENC_SELECT,10);assert(!cb_snapshot.bank_factory && !cb_snapshot.bank_occupied);
    held_save();assert(!extra_lengths[1]);quiet_service();assert(extra_lengths[1]==CB_SLOT_SIZE);
    assert(cb_snapshot.bank_occupied && !strcmp(cb_snapshot.bank_origin,"USER 01"));
    assert(!cb_snapshot.bank_modified);origin=cb_library.origin;
    tap(CB_BTN_HOME);turn(CB_ENC_K1,1);previous=cb_core.bank;hold_button(CB_BTN_SEL);
    held_save();assert(cb_snapshot.bank_confirm==CB_BANK_STORE && !cb_bank_request);
    turn(CB_ENC_SELECT,1);turn(CB_ENC_SELECT,-1);held_save();assert(cb_bank_confirm==CB_BANK_STORE && !cb_bank_request);
    now+=3001;cb_app_control(32,now);held_save();assert(cb_bank_confirm==CB_BANK_STORE && !cb_bank_request);
    held_save();quiet_service();assert(cb_library.origin.fingerprint==cb_bank_fingerprint(&previous));
    /* Clear has a separate second confirmation; undo is about loads only. */
    tap(CB_BTN_REC);assert(cb_bank_confirm==CB_BANK_CLEAR);tap(CB_BTN_REC);quiet_service();assert(!cb_snapshot.bank_occupied);
    tap(CB_BTN_PLAY);quiet_service();assert(!memcmp(&previous,&cb_core.bank,sizeof previous));
    /* Restore empty and occupied records independently; corruption is isolated. */
    for(i=0;i<16;i++) {
        cb_bank_slot_t slot={0},loaded;uint8_t p[CB_SLOT_SIZE];
        slot.bank=autumn;slot.occupied=1;cb_user_bank_name((uint8_t)i,slot.name);
        assert(cb_slot_encode(&slot,p,sizeof p)==CB_OK && cb_slot_write((uint8_t)i,&slot)==CB_OK);
        assert(cb_slot_read((uint8_t)i,&loaded)==CB_OK && !memcmp(&loaded.bank,&autumn,sizeof autumn));
        p[8]=0;assert(cb_slot_decode(&loaded,p,sizeof p)==CB_INVALID);
    }
    extra_records[5][70]^=1;
    { cb_bank_slot_t slot;assert(cb_slot_read(4,&slot)==CB_INVALID && !slot.occupied);assert(cb_slot_read(5,&slot)==CB_OK && slot.occupied); }
    /* Flash failure must retain directory/origin; a busy result must retain undo. */
    cb_bank_index=11;cb_slot_names[1][0]=0;fail_write=1;held_save();quiet_service();fail_write=0;
    assert(!cb_slot_names[1][0]);
    cb_bank_index=0;cb_bank_queue(CB_BANK_LOAD,now);quiet_service();
    previous=cb_core.bank;key(1u<<7);assert(cb_library_undo(&cb_library,&cb_core)==CB_BUSY);key(0);
    assert(!memcmp(&previous,&cb_core.bank,sizeof previous));
    /* Explicit session SAVE, reboot, and revert preserve origin plus its star. */
    cb_library.origin=origin;tap(CB_BTN_HOME);turn(CB_ENC_K1,1);held_save();quiet_service();
    assert(cb_origin_read(&origin)==CB_OK && !strcmp(origin.name,"USER 01"));
    read_saved=1;fresh();assert(!strcmp(cb_snapshot.bank_origin,"USER 01") && cb_snapshot.bank_modified);
    /* A stalled main loop restarts the quiet proof for slot writes. */
    memset(extra_lengths,0,sizeof extra_lengths);read_saved=0;fresh();hold_button(CB_BTN_SEL);
    turn(CB_ENC_SELECT,10);held_save();assert(cb_bank_request==CB_BANK_STORE);
    cb_autosave.started=1;cb_autosave.audio=0;cb_autosave.service=now-1000;
    cb_app_service(now);assert(cb_bank_request==CB_BANK_STORE && !extra_lengths[1]);
    for(i=0;i<9;i++) { now+=100;cb_app_service(now);assert(!extra_lengths[1]); }
    now+=100;cb_app_service(now);assert(extra_lengths[1]==CB_SLOT_SIZE);cb_app_control(32,now);
    /* The two-second write interval also covers store/clear attempts. */
    turn(CB_ENC_SELECT,1);held_save();assert(cb_bank_request==CB_BANK_STORE);
    for(i=0;i<10;i++) { now+=100;cb_app_service(now);assert(!extra_lengths[2]); }
    quiet_service();assert(extra_lengths[2]==CB_SLOT_SIZE);
    /* A newly corrupt slot becomes empty in the live directory on recall. */
    extra_records[2][30]^=1;tap(CB_BTN_PLAY);quiet_service();assert(!cb_snapshot.bank_occupied && cb_snapshot.bank_corrupt);
    assert(cb_snapshot.bank_row_state[cb_snapshot.bank_index-cb_snapshot.bank_row_start]==2);
    puts("ChordBoy banks: factory codec/registers, busy load/undo, quiet save, content star, 16 slots, isolation, confirmations, clear, origin/session PASS");
    return 0;
}
