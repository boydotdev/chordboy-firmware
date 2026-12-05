/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#define CB_CUSTOM_STORE 1
#define main chordboy_web_main
#include "../web/emu/chordboy_web.c"
#undef main
#define __attribute__(x)
static uint8_t nor[0x100000], previous[8192];
static int fail_bytes=-1,store_calls;
static int st_read(uint32_t off,void *p,uint32_t n) { memcpy(p,nor+off,n);return 0; }
static int st_erase(uint32_t off) { memset(nor+off,255,4096);return 0; }
static int st_prog(uint32_t off,const void *p,uint32_t n) {
    const uint8_t *s=p; uint32_t i;
    for(i=0;i<n;i++) { if(!fail_bytes)return -1;if(fail_bytes>0)fail_bytes--;nor[off+i]&=s[i]; }
    return 0;
}
#define FELUCCA_APP_STORAGE_COUNT CB_STORAGE_COUNT
#define FELUCCA_APP_STORAGE_SECTOR(obj,copy) if((obj)>=CB_SLOT_ST_BASE) return CB_SLOT_SECTOR(obj,copy)
#include "../firmware/src/storage.c"
static uint32_t store_object(uint8_t object) {
    if(object>=CB_STORE_SLOT0) return CB_SLOT_ST_BASE+object-CB_STORE_SLOT0;
    if(object==CB_STORE_ORIGIN) return OBJ_PROJECT0+2;
    return object>=2?OBJ_UPRESET0+object-2:OBJ_PROJECT0+object;
}
int cb_store_read(uint8_t object,void *p,uint32_t n) {
    return st_load(store_object(object),p,n);
}
int cb_store_write(uint8_t object,const void *p,uint32_t n) {
    store_calls++;
    return st_save(store_object(object),p,n);
}
static uint8_t reply[32];
static int ota_send_msg(uint32_t cmd,const uint8_t *p,uint32_t n) { assert(cmd==0x61);memcpy(reply,p,n);return 0; }
#define CB_PATCH_BACKUP 1
#include "../firmware/chordboy/backup.c"
static void render(void) { web_render(1024); }
static void tap(uint8_t b) { web_buttons(1u<<b);render();web_buttons(0);render(); }
static void turn(uint8_t k,int d) { web_enc(k,d);render(); }
static void enter_fx(void) {
    tap(CB_BTN_HOME);web_buttons(1u<<CB_BTN_GLO);render();
    web_buttons((1u<<CB_BTN_GLO)|(1u<<CB_BTN_FX));render();web_buttons(0);render();
    assert(cb_snapshot.view==CB_VIEW_FX);
}
static void page(uint8_t p) { turn(CB_ENC_SELECT,(int)p-cb_fx_page);assert(cb_snapshot.fx_page==p); }
static void settle(void) { unsigned i;for(i=0;i<20;i++)web_render(4096); }
static void save_quiet(void) { web_keys(0);settle();cb_platform_patch_service(1);render(); }
static void request(const uint8_t *p,uint32_t n,uint8_t status) {
    assert(cb_backup_command(0x60,p,n));assert(reply[0]==status);
}
static void write_bank(uint8_t id,const uint8_t *p) {
    uint8_t q[28]={1,id};unsigned off;
    cb_put16(q+2,CB_PATCH_BANK_SIZE);cb_put32(q+4,cb_record_crc(p,CB_PATCH_BANK_SIZE));request(q,8,CB_OK);
    for(off=0;off<CB_PATCH_BANK_SIZE;off+=24) {
        unsigned n=CB_PATCH_BANK_SIZE-off;if(n>24)n=24;
        q[0]=2;cb_put16(q+2,(uint16_t)off);memcpy(q+4,p+off,n);request(q,n+4,CB_OK);
    }
    cb_audio_nonzero=0;cb_app_panic();cb_audio_seen=cb_audio_revision;cb_autosave.audio=fm1_ms-1000;
    q[0]=3;request(q,2,CB_OK);
}
static int cb_test_sent(unsigned n)
{
    unsigned v;
    for (v = 0; v < 16; v++) if (cb_send_count[v][n]) return 1;
    return 0;
}
static void range_and_ownership(void) {
    unsigned type,k,i;uint8_t ownership[16];uint32_t held;
    static const char *const labels[9][3]={
        {"INS A","INS B","INS C"},{"DRIVE","TONE","LEVEL"},{"DRIVE","TONE","LEVEL"},
        {"DRIVE","TONE","LEVEL"},{"DRIVE","TONE","LEVEL"},{"BITS","RATE","LPF"},
        {"RATE","DEPTH","FDBK"},{"RATE","DEPTH","FDBK"},{"RATE","DEPTH","FDBK"}};
    enter_fx();page(0);web_keys(1u<<7);render();held=cb_core.held;cb_output_pitches(ownership);
    for(type=0;type<IT_N;type++) {
        turn(CB_ENC_K1,(int)type-cb_fx_target[0]);assert(cb_fx_target[0]==(int)type);
        assert(!strcmp(cb_snapshot.fx_values[0],N_ITYPE[type]));
        for(k=1;k<4;k++) {
            assert(!strcmp(cb_snapshot.fx_labels[k],labels[type][k-1]));
            turn(CB_ENC_K1+k,32767);assert(cb_fx_target[k]==127);
            turn(CB_ENC_K1+k,-32768);assert(cb_fx_target[k]==0);
            turn(CB_ENC_K1+k,64);assert(cb_fx_target[k]==64);
        }
        assert(cb_core.held==held);
        for(i=0;i<16;i++) assert(cb_snapshot.owned_pitch_bits[i]==ownership[i]);
        for(i=60;i<=67;i++) if(i==60 || i==64 || i==67) assert(cb_local_count[i]);
        for(i=0;i<NVOICE;i++) if(trk[0].v[i].active) assert(trk[0].v[i].gate);
    }
    page(2);
    { int16_t from=trk[0].p[P_DIST]; cb_platform_fx_edit(0,32767);
      assert(cb_fx_target[5]==127 && trk[0].p[P_DIST]==from);
      cb_fx_smooth();assert(trk[0].p[P_DIST]==from+(from<127)); }
    page(1);turn(CB_ENC_K1,-32768);assert(cb_fx_target[4]==0);
    turn(CB_ENC_K1,32767);assert(cb_fx_target[4]==127);
    page(2);for(k=0;k<4;k++) {
        turn(CB_ENC_K1+k,32767);assert(cb_fx_target[5+k]==127);
        turn(CB_ENC_K1+k,-32768);assert(cb_fx_target[5+k]==0);
        turn(CB_ENC_K1+k,20+k);
    }
    for(type=3;type<6;type++) { page((uint8_t)type); for(k=0;k<4;k++) {
        uint8_t p=cb_fx_rows[type][k]; if(p==255) continue;
        turn(CB_ENC_K1+k,32767);assert(cb_fx_global_target[p]==GP[p].max);
        turn(CB_ENC_K1+k,-32768);assert(cb_fx_global_target[p]==GP[p].min);
    } }
    web_keys(0);render();assert(!cb_core.held);
    for(i=0;i<128;i++) assert(!cb_local_count[i] && !cb_test_sent(i));
    page(2);assert(cb_snapshot.sound_modified);
    tap(CB_BTN_EDIT);assert(!cb_snapshot.sound_modified);
    turn(CB_ENC_K1,1);assert(cb_snapshot.sound_modified);
    tap(CB_BTN_HOME);web_keys(1u<<7);render();
    turn(CB_ENC_PRESETS,1);assert(cb_snapshot.fx_confirm==2 && cb_core.held);
    tap(CB_BTN_HOME);assert(!cb_snapshot.fx_confirm && cb_snapshot.sound_modified && cb_core.held);
    turn(CB_ENC_PRESETS,1);turn(CB_ENC_PRESETS,1);
    assert(!cb_snapshot.sound_modified && !cb_core.held);
    web_keys(0);render();
}
static void patches_and_session(void) {
    unsigned i,k;int calls;cb_sound_t expected;cb_settings_t capture=cb_settings,restored;uint8_t record[CB_SETTINGS_SIZE];
    cb_factory(0,1);enter_fx();page(0);turn(CB_ENC_K1,IT_CRUSH);turn(CB_ENC_K2,11);
    page(2);turn(CB_ENC_K3,13);web_keys(1u<<7);render();
    calls=store_calls;tap(CB_BTN_SAVE);assert(cb_patch_pending && store_calls==calls);
    cb_platform_capture(&capture);expected=capture.sound;
    /* Active owner blocks main-loop flash; saving does not silence the chord. */
    cb_app_service(fm1_ms);assert(store_calls==calls && cb_core.held);
    save_quiet();assert(cb_user_slot==1 && !cb_snapshot.sound_modified);
    assert(up_used(0) && !memcmp(up_rec(0)->name,"SOFT PAD 2",10));
    for(i=0;i<P_COUNT;i++) assert(up_value(up_rec(0),i)==expected.param[i]);
    /* Reload all FX exactly through the real output adapter after reboot. */
    cb_platform_patch_boot();cb_factory(0,0);
    for(k=0;k<300 && !cb_user_slot;k++) cb_platform_browse(1,0);
    assert(cb_user_slot==1);cb_platform_capture(&capture);
    for(i=0;i<9;i++) assert(capture.sound.param[cb_fx_ids[i]]==expected.param[cb_fx_ids[i]]);
    assert(!cb_fx_modified());
    /* Existing user slot takes an explicit second SAVE; HOME cancels. */
    enter_fx();page(2);turn(CB_ENC_K1,1);tap(CB_BTN_SAVE);assert(cb_patch_confirm && !cb_patch_pending);
    tap(CB_BTN_HOME);assert(!cb_patch_confirm);
    enter_fx();tap(CB_BTN_SAVE);tap(CB_BTN_SAVE);save_quiet();assert(!cb_snapshot.sound_modified);
    /* A later edit while the flash request waits must remain modified. */
    turn(CB_ENC_K1,1);tap(CB_BTN_SAVE);tap(CB_BTN_SAVE);turn(CB_ENC_K2,1);
    save_quiet();assert(cb_snapshot.sound_modified);
    /* Session stores target values, even before the DSP glide has completed. */
    cb_platform_capture(&capture);assert(cb_settings_encode(&capture,record,sizeof record)==CB_OK);
    assert(cb_settings_decode(&restored,record,sizeof record)==CB_OK);
    assert(cb_persistence_save_settings(&capture)==CB_OK);
    memset(&restored,0,sizeof restored);
    assert(cb_persistence_load_settings(&restored)==CB_OK);
    assert(restored.sound.fx_origin_valid && restored.sound.user_slot==capture.sound.user_slot);
    cb_platform_sound(&restored.sound);cb_output_globals(&restored);cb_platform_capture(&capture);
    for(i=0;i<P_COUNT;i++) assert(capture.sound.param[i]==restored.sound.param[i]);
    for(i=0;i<G_COUNT;i++) assert(capture.global[i]==restored.global[i]);
    assert(cb_fx_modified() && cb_user_slot==restored.sound.user_slot);
    assert(!memcmp(cb_fx_original,restored.sound.fx_original,sizeof cb_fx_original));
    assert(!strcmp(cb_source_name,restored.sound.source_name));
    /* Independent invalid slots cannot hide a healthy neighbour. */
    up_bank[0].r[1]=up_bank[0].r[0];up_bank[0].r[1].used=0;
    up_bank[0].r[2]=up_bank[0].r[0];up_bank[0].r[2].ver=99;
    up_bank[0].r[3]=up_bank[0].r[0];up_bank[0].r[3].packed[0]=255;
    up_bank_check(0,sizeof up_bank[0]);assert(up_used(0) && !up_used(1) && !up_used(2) && !up_used(3));
    /* Both 16-slot banks, all 32 slots, retain their bit-exact FX values. */
    for(k=0;k<32;k++) {
        *up_rec(k)=*up_rec(0);up_set_value(up_rec(k),P_DLY,(int16_t)k);
    }
    for(k=0;k<2;k++) {
        up_bank[k].magic=UP_BANK_MAGIC;up_bank[k].rsize=192;up_bank[k].nslot=16;
        assert(!cb_store_write((uint8_t)(2+k),&up_bank[k],sizeof up_bank[k]));
    }
    cb_platform_patch_boot();
    for(k=0;k<32;k++) { cb_sound_t s=cb_user_sound(k);assert(up_used(k) && s.param[P_DLY]==(int)k); }
    /* No free slot: first SAVE prompts before replacing U01. */
    cb_factory(0,1);cb_platform_fx_action(2);assert(cb_patch_confirm && !cb_patch_pending);cb_platform_fx_action(0);
}
static void storage_and_backup(void) {
    unsigned cut,i;up_bank_t a=up_bank[0],b=a,got;uint8_t raw[CB_PATCH_BANK_SIZE],q[4];
    a.magic=b.magic=UP_BANK_MAGIC;a.rsize=b.rsize=192;a.nslot=b.nslot=16;
    memset(nor+0xDC000,255,8192);assert(!cb_store_write(2,&a,sizeof a));
    memcpy(previous,nor+0xDC000,8192);up_set_value(&b.r[0],P_REV,17);
    for(cut=0;cut<sizeof a+32;cut++) {
        memcpy(nor+0xDC000,previous,8192);fail_bytes=(int)cut;
        assert(cb_store_write(2,&b,sizeof b));fail_bytes=-1;
        assert(cb_store_read(2,&got,sizeof got)==sizeof got && !memcmp(&a,&got,sizeof a));
    }
    assert(!cb_store_write(2,&b,sizeof b));nor[0xDD000+256+27]^=1;
    assert(cb_store_read(2,&got,sizeof got)==sizeof got && !memcmp(&a,&got,sizeof a));
    /* Real protocol chunks and restores both unchanged UPB1 payloads. */
    memcpy(raw,&a,sizeof raw);write_bank(2,raw);write_bank(3,raw);
    for(i=0;i<sizeof raw;i+=24) {
        q[0]=0;q[1]=3;cb_put16(q+2,(uint16_t)i);request(q,4,CB_OK);
        assert(cb_get16(reply+2)==sizeof raw && !memcmp(reply+6,raw+i,sizeof raw-i<24?sizeof raw-i:24));
    }
    q[0]=4;q[1]=0;request(q,2,CB_OK);
    raw[0]^=1;assert(!cb_patch_bank_valid(raw,sizeof raw));
}
static void render_evidence(void) {
    unsigned i,j;FILE *f=fopen("build/chordboy-fx-before-after.wav","wb");uint8_t h[44]={0};double before=0,after=0;
    assert(f);memcpy(h,"RIFF",4);cb_put32(h+4,36+44100*4);memcpy(h+8,"WAVEfmt ",8);
    cb_put32(h+16,16);cb_put16(h+20,1);cb_put16(h+22,2);cb_put32(h+24,44100);
    cb_put32(h+28,176400);cb_put16(h+32,4);cb_put16(h+34,16);memcpy(h+36,"data",4);cb_put32(h+40,44100*4);fwrite(h,1,44,f);
    cb_app_panic();cb_factory(0,1);cb_settings.mode=CB_MODE_OFF;web_keys(0);render();web_keys(1u<<7);render();
    for(i=0;i<2;i++) {
        if(i) { enter_fx();page(0);turn(CB_ENC_K1,IT_FOLD);turn(CB_ENC_K2,50); }
        for(j=0;j<22050;) {
            unsigned n=22050-j,k;if(n>4096)n=4096;web_render(n);j+=n;
            for(k=0;k<n;k++) {
                uint8_t frame[4];int16_t l=(int16_t)clamp((int32_t)(host_l[k]*32768),-32768,32767),r=(int16_t)clamp((int32_t)(host_r[k]*32768),-32768,32767);
                cb_put16(frame,(uint16_t)l);cb_put16(frame+2,(uint16_t)r);fwrite(frame,1,4,f);
                if(i) after+=fabs(host_l[k]);else before+=fabs(host_l[k]);
            }
        }
    }
    fclose(f);assert(before>1 && after>1 && fabs(after-before)>1);
    web_keys(0);render();assert(!cb_core.held);
    printf("Chord render: dry %.3f / FX %.3f energy; build/chordboy-fx-before-after.wav\n",before,after);
    cb_draw(0);f=fopen("build/chordboy-fx.ppm","wb");assert(f);fprintf(f,"P6\n240 240\n255\n");
    for(i=0;i<240*240;i++) { uint16_t v=(host_fb[i]>>8)|(host_fb[i]<<8);uint8_t rgb[3]={(v>>11)*255/31,((v>>5)&63)*255/63,(v&31)*255/31};fwrite(rgb,1,3,f); }fclose(f);
}
static void editor_browser(void) {
    unsigned i;int16_t value;uint8_t owned[16];
    cb_app_panic();web_keys(0);render();memset(up_bank,0,sizeof up_bank);cb_factory(0,1);
    tap(CB_BTN_HOME);tap(CB_BTN_EDIT);assert(cb_snapshot.view==CB_VIEW_SOUND && !cb_snapshot.sound_browser);
    web_keys(1u<<7);render();cb_output_pitches(owned);value=trk[0].p[P_ATK];
    turn(CB_ENC_K1,1);assert(cb_snapshot.sound_raw[0]==value+1 && cb_snapshot.sound_modified);
    turn(CB_ENC_K1,-1);assert(!cb_snapshot.sound_modified);turn(CB_ENC_K1,1);
    assert(!memcmp(owned,cb_snapshot.owned_pitch_bits,16));
    tap(CB_BTN_SAVE);assert(cb_patch_pending);save_quiet();assert(cb_user_slot==1 && !cb_snapshot.sound_modified);
    assert(up_value(up_rec(0),P_ATK)==value+1);
    cb_factory(0,1);turn(CB_ENC_PRESETS,1);assert(cb_snapshot.sound_browser==1);
    /* Browser sends share the live-FX/save adapter and preserve its page. */
    cb_platform_fx_page(4-cb_fx_page);
    for(i=0;i<4;i++) {
        uint32_t notice=cb_snapshot.notice_id;
        int16_t send=cb_fx_target[5+i];turn((uint8_t)(CB_ENC_K1+i),send? -1:1);
        assert(cb_fx_target[5+i]==send+(send? -1:1) && cb_fx_page==4);
        assert(cb_snapshot.sound_modified && cb_snapshot.notice_id==notice+1);
        assert(cb_snapshot.message[0]=='K' && cb_snapshot.message[1]=='1'+i);
        turn((uint8_t)(CB_ENC_K1+i),send?1:-1);assert(!cb_snapshot.sound_modified);
    }
    turn(CB_ENC_K4,1);tap(CB_BTN_SAVE);save_quiet();
    assert(cb_user_slot && !cb_snapshot.sound_modified && up_value(up_rec(cb_user_slot-1),P_REV)==cb_fx_target[8]);
    cb_factory(0,1);
    for(i=0;i<300 && !cb_user_slot;i++)turn(CB_ENC_PRESETS,1);
    assert(cb_user_slot==1 && cb_snapshot.sound_row_user[cb_snapshot.sound_row_selected]);
    assert(cb_snapshot.sound_raw[0]==value+1);
    web_buttons(1u<<CB_BTN_GLO);render();turn(CB_ENC_PRESETS,1);web_buttons(0);render();
    assert(cb_snapshot.sound_browser==2 && cb_snapshot.sound_row_count==5);
    assert(!strcmp(cb_snapshot.sound_rows[cb_snapshot.sound_row_selected],cb_snapshot.engine_name));
    puts("ChordBoy pixel editor: reversible envelope edits, ownership, user save/reload and browser windows PASS");
}
int main(void) {
    memset(nor,255,sizeof nor);web_boot();settle();range_and_ownership();patches_and_session();storage_and_backup();render_evidence();editor_browser();
    puts("ChordBoy FX: labels/ranges, smoothing, held ownership, undo/discard, all user slots, overwrite/cancel, queued writes, session, every-byte power cuts, backup and chord render PASS");return 0;
}
