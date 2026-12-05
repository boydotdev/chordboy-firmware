/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#define main performance_main
#include "chordboy_performance_test.c"
#undef main
static uint32_t fm1_ms;
static uint8_t response_body[32];static uint32_t response_len;
static int ota_send_msg(uint32_t cmd,const uint8_t *body,uint32_t n) {
    assert(cmd==0x61 && n<=32);memcpy(response_body,body,n);response_len=n;return 0;
}
#include "../firmware/chordboy/backup.c"
static void request(const uint8_t *p,uint32_t n,uint8_t status) {
    cb_app_service(fm1_ms);
    assert(cb_backup_command(0x60,p,n)); assert(response_len>=6 && response_body[0]==status);
}
static void put_begin(uint8_t object,const uint8_t *p,uint16_t n) {
    uint8_t q[8]={1,object};cb_put16(q+2,n);cb_put32(q+4,cb_record_crc(p,n));request(q,8,CB_OK);
}
static void put_data(uint8_t object,const uint8_t *p,uint16_t n) {
    uint16_t off;
    for(off=0;off<n;off+=24) {
        uint8_t q[28]={2,object};uint16_t count=n-off<24?n-off:24;
        cb_put16(q+2,off);memcpy(q+4,p+off,count);request(q,4+count,CB_OK);
    }
}
static void autosave_integration(void) {
    unsigned i; uint32_t edited;
    read_saved=0; fresh();
    {
        cb_event_t e={0}; e.kind=CB_EV_ENCODER; e.id=CB_ENC_K1; e.delta=1;
        assert(cb_input_push(&e)==CB_OK); e.delta=-1; assert(cb_input_push(&e)==CB_OK);
        cb_app_control(32,1000);
        assert(cb_core.bank.pad[7].octave==0 && cb_core.dirty && cb_autosave.edit==1000);
    }
    fresh();
    /* Selection and recall never write, even after long quiet service. */
    key(1u<<9);key(0);
    for(i=0;i<30;i++) { now+=100;cb_app_control(32,now);cb_app_service(now); }
    assert(!saves && !cb_core.dirty);
    turn(CB_ENC_K1,1);edited=now;
    cb_settings.motion=0; /* unrelated unsaved Option must stay out of bank autosave */
    for(i=0;i<14;i++) { now+=100;cb_app_control(32,now);cb_app_service(now); }
    assert(!saves);
    now=edited+1500;cb_app_control(32,now);cb_app_service(now);
    assert(saves==1 && !cb_core.dirty && saved_bank.pad[9].octave==1);
    turn(CB_ENC_K1,1);audio_quiet=0;
    for(i=0;i<21;i++) { now+=100;cb_app_control(32,now);cb_app_service(now); }
    assert(saves==1 && cb_core.dirty);
    audio_quiet=1;
    audio_revision++; /* a brief audible block occurred wholly between main-loop polls */
    now+=100;cb_app_service(now);assert(saves==1 && cb_autosave.audio==now);
    for(i=0;i<9;i++) { now+=100;cb_app_control(32,now);cb_app_service(now); }
    assert(saves==1);
    now+=100;edit_during_write=1;cb_app_service(now);
    assert(saves==2 && cb_core.dirty); /* newer edit not acknowledged */
    /* Busy ownership guards silent gaps, and a failed write retains dirty. */
    cb_core.held=1;
    for(i=0;i<25;i++) { now+=100;cb_app_service(now); }
    assert(saves==2);cb_core.held=0;fail_write=1;now+=100;cb_app_service(now);
    assert(saves==3 && cb_core.dirty);fail_write=0;
    for(i=0;i<19;i++) { now+=100;cb_app_service(now); }
    assert(saves==3);now+=100;cb_app_service(now);assert(saves==4 && !cb_core.dirty);
}
static void bank_wire_checks(void) {
    uint8_t wire[CB_SETTINGS_SIZE],q[8];unsigned slot,off;cb_bank_slot_t bank={0},decoded;
    cb_bank_origin_t origin={{0},0};
    read_saved=0;memset(extra_lengths,0,sizeof extra_lengths);fresh();fm1_ms=12000;
    cb_autosave.started=1;cb_autosave.service=fm1_ms;cb_autosave.audio=0;
    assert(cb_bank_deserialize(&bank.bank,cb_factory_payload[3],147)==CB_OK);bank.occupied=1;
    for(slot=0;slot<16;slot++) {
        uint8_t object=(uint8_t)(16+slot);cb_user_bank_name((uint8_t)slot,bank.name);
        assert(cb_slot_encode(&bank,wire,sizeof wire)==CB_OK);
        put_begin(object,wire,CB_SLOT_SIZE);put_data(object,wire,CB_SLOT_SIZE);
        q[0]=3;q[1]=object;cb_core.held=1;request(q,2,CB_BUSY);cb_core.held=0;request(q,2,CB_OK);
        assert(!strcmp(cb_slot_names[slot],bank.name));
        for(off=0;off<CB_SLOT_SIZE;off+=24) {
            q[0]=0;q[1]=object;cb_put16(q+2,(uint16_t)off);request(q,4,CB_OK);
            assert(cb_get16(response_body+2)==CB_SLOT_SIZE && !memcmp(response_body+6,wire+off,response_len-6));
        }
    }
    /* A bad slot exports an explicit, valid empty tombstone. */
    extra_records[4][100]^=1;q[0]=0;q[1]=19;cb_put16(q+2,0);request(q,4,CB_OK);
    assert(cb_slot_decode(&decoded,cb_transfer,cb_transfer_size)==CB_OK && !decoded.occupied);
    assert(cb_slot_read(4,&decoded)==CB_OK && decoded.occupied);
    /* Read current RAM keys, including edits before autosave. */
    cb_core_set_bank(&cb_core,&bank.bank);cb_core.bank.pad[0].octave++;
    q[0]=0;q[1]=0;cb_put16(q+2,0);request(q,4,CB_OK);
    { cb_bank_t live;assert(cb_bank_deserialize(&live,cb_transfer,cb_transfer_size)==CB_OK && live.pad[0].octave==cb_core.bank.pad[0].octave); }
    /* Consecutive COMMITs may arrive before a control tick. The last origin
     * must survive a pending session restore, not be overwritten by old data. */
    assert(cb_bank_serialize(&bank.bank,wire,sizeof wire)==CB_OK);
    put_begin(0,wire,147);put_data(0,wire,147);q[0]=3;q[1]=0;request(q,2,CB_OK);
    assert(cb_settings_encode(&cb_settings,wire,sizeof wire)==CB_OK);
    put_begin(1,wire,360);put_data(1,wire,360);q[1]=1;request(q,2,CB_OK);
    cb_bank_name_copy(origin.name,"MAIDEN VOYAGE");origin.fingerprint=cb_bank_fingerprint(&bank.bank);
    assert(cb_origin_encode(&origin,wire,sizeof wire)==CB_OK);
    put_begin(CB_STORE_ORIGIN,wire,CB_ORIGIN_SIZE);put_data(CB_STORE_ORIGIN,wire,CB_ORIGIN_SIZE);q[1]=CB_STORE_ORIGIN;request(q,2,CB_OK);
    cb_app_control(32,fm1_ms);assert(!strcmp(cb_snapshot.bank_origin,"MAIDEN VOYAGE") && !cb_snapshot.bank_modified);
    /* Inner bank validation is independent of outer record CRC. */
    assert(cb_slot_encode(&bank,wire,sizeof wire)==CB_OK);wire[25+8]=255;
    cb_put32(wire+25+143,cb_record_crc(wire+25,143));cb_put32(wire+172,cb_record_crc(wire,172));
    put_begin(31,wire,CB_SLOT_SIZE);put_data(31,wire,CB_SLOT_SIZE);q[1]=31;request(q,2,CB_INVALID);
    puts("ChordBoy bank USB: all 16 slots, live keys, tombstones, held guards, nested validation, consecutive restore/origin PASS");
}
int main(void) {
    uint8_t data[CB_SETTINGS_SIZE], q[8]; cb_bank_t bank={0};unsigned i;
    autosave_integration();
    fresh();fm1_ms=2000;cb_autosave.audio=0;cb_autosave.started=1;cb_autosave.service=fm1_ms;
    assert(!cb_backup_command(0x11,0,0));
    q[0]=0;q[1]=99;request(q,4,CB_INVALID);
    bank.pad[7]=(cb_pad_memory_t){11,-2,3,4,7};
    assert(cb_bank_serialize(&bank,data,sizeof data)==CB_OK);
    put_begin(0,data,147);q[0]=3;q[1]=0;request(q,2,CB_INVALID);assert(!saves);
    q[0]=2;q[1]=0;cb_put16(q+2,1);q[4]=0;request(q,5,CB_INVALID); /* out of order */
    put_data(0,data,147);q[0]=3;q[1]=0;cb_core.held=1;request(q,2,CB_BUSY);assert(!saves);
    cb_core.held=0;request(q,2,CB_OK);assert(saves==1 && cb_bank_restore_pending);
    cb_app_control(32,fm1_ms);assert(!memcmp(&bank,&cb_core.bank,sizeof bank) && !cb_core.dirty);
    /* Read returns exactly the saved bytes in bounded chunks. */
    read_saved=1;
    for(i=0;i<147;i+=24) {
        q[0]=0;q[1]=0;cb_put16(q+2,(uint16_t)i);request(q,4,CB_OK);
        assert(cb_get16(response_body+2)==147 && cb_get16(response_body+4)==i);
        assert(!memcmp(response_body+6,data+i,response_len-6));
    }
    /* Corrupt or semantically invalid payload never reaches storage. */
    data[20]^=1;put_begin(0,data,147);put_data(0,data,147);
    q[0]=3;q[1]=0;request(q,2,CB_INVALID);assert(saves==1);
    assert(cb_bank_serialize(&bank,data,sizeof data)==CB_OK);
    data[8+5*7]=255;cb_put32(data+143,cb_record_crc(data,143));
    put_begin(0,data,147);put_data(0,data,147);request(q,2,CB_INVALID);assert(saves==1);
    fm1_ms+=10001;cb_backup_poll();assert(!cb_backup_busy);
    /* Unsaved sound and FX parameter values survive session transfer. */
    cb_settings.sound.param_count=128;cb_settings.global_count=32;
    for(i=0;i<128;i++)cb_settings.sound.param[i]=(int16_t)((int)i-64);
    cb_settings.global[31]=1234;cb_settings.mode=CB_MODE_NONE;
    assert(cb_settings_encode(&cb_settings,data,sizeof data)==CB_OK);
    cb_autosave.service=fm1_ms;cb_autosave.audio=fm1_ms-1000;
    put_begin(1,data,360);put_data(1,data,360);q[0]=3;q[1]=1;request(q,2,CB_OK);
    assert(saves==2 && saved_settings.sound.param[0]==-64 && saved_settings.sound.param[127]==63 && saved_settings.global[31]==1234);
    cb_app_control(32,fm1_ms);assert(cb_settings.mode==CB_MODE_NONE);
    /* Options don't edit bank; reset is a two-tap, selected-only bank edit. */
    read_saved=0;fresh();tap(CB_BTN_GLO);turn(CB_ENC_K1,1);
    assert(cb_settings.bare_key==1 && !cb_core.dirty);
    assert(cb_settings.atmosphere==1 && cb_snapshot.atmosphere==1);
    turn(CB_ENC_SELECT,CB_OPT_SPLASH);
    assert(cb_snapshot.option_index==CB_OPT_SPLASH && CB_OPT_SPLASH==CB_OPT_MOTION+1 && CB_OPT_ABOUT==CB_OPT_SPLASH+1);
    turn(CB_ENC_K1,-1);assert(!cb_settings.atmosphere && !cb_snapshot.atmosphere && cb_snapshot.settings_dirty);
    turn(CB_ENC_K1,1);assert(cb_settings.atmosphere==1 && cb_snapshot.atmosphere==1 && !cb_core.dirty);
    turn(CB_ENC_SELECT,-CB_OPT_SPLASH);
    turn(CB_ENC_SELECT,1);bank=cb_core.bank;cb_core.bank.pad[7].voicing=3;
    tap(CB_BTN_OCT_PLUS);assert(cb_core.bank.pad[7].voicing==3 && cb_snapshot.reset_armed);
    tap(CB_BTN_OCT_PLUS);assert(cb_core.bank.pad[7].voicing==0 && cb_core.dirty);
    assert(!memcmp(&cb_core.bank,&bank,sizeof bank));
    /* GLO+SAVE at hold_ms does nothing; 1000 ms queues one revert. */
    read_saved=1;saved_bank=bank;saved_settings=cb_settings;saved_settings.motion=0;
    btn(1u<<CB_BTN_GLO);btn(buttons|(1u<<CB_BTN_SAVE));
    now=cb_save_down+400;cb_app_control(32,now);assert(!cb_save_requested && !cb_revert_requested);
    now=cb_save_down+999;cb_app_control(32,now);assert(!cb_revert_requested);
    now++;cb_app_control(32,now);assert(cb_revert_requested);cb_app_service(now);
    cb_app_control(32,now);assert(cb_settings.motion==0 && !cb_revert_requested);
    bank_wire_checks();
    puts("ChordBoy USB/Options: bounded transfer, guards, CRC/schema rejection, live reload, full sound+FX, reset and 1s restore PASS");
    return 0;
}
