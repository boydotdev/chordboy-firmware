/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Reuse the platform's format, validation and count migrations only. Its UI,
 * editor, sequencer and preset loading policy are deliberately not composed. */
#define UP_HOST
#include "../src/upreset.c"
#undef UP_HOST
static cb_result_t cb_patch_result;
static up_rec_t cb_patch_request;
static uint8_t cb_patch_destination;
static up_bank_t cb_patch_stage __attribute__((section(".pool")));
static void cb_fx_saved(void);
static uint8_t cb_user_used(uint32_t k)
{
    uint32_t i;
    if (!up_used(k)) return 0;
    for(i=0;i<12 && up_rec(k)->name[i];i++)
        if((uint8_t)up_rec(k)->name[i]<32 || (uint8_t)up_rec(k)->name[i]>126) return 0;
    /* This editor creates factory-derived FM6 records only; custom OWN/bank
     * voices need companion stores that are not part of this app. */
    if(up_rec(k)->engine==ENGI_FM6 && up_value(up_rec(k),up_rec(k)->np-1)>=FM6_NFACTORY) return 0;
    for (i=0;i<sizeof CB_ENGINES;i++) if (up_rec(k)->engine==CB_ENGINES[i]) return 1;
    return 0;
}
static cb_sound_t cb_user_sound(uint32_t k)
{
    cb_sound_t s={0}; int16_t defaults[P_COUNT]; uint32_t i;
    if(!cb_user_used(k)) return s;
    s.engine=up_rec(k)->engine; s.param_count=P_COUNT;
    for(i=0;i<P_COUNT;i++) defaults[i]=param_desc_of(s.engine,i)->def;
    up_params(up_rec(k),s.param,defaults);
    if(up_rec(k)->ver==1 && s.engine==ENGI_PHYS) phys_legacy(&s.param[P_E0]);
    for(i=0;i<P_COUNT;i++) s.param[i]=(int16_t)param_fit(param_desc_of(s.engine,i),s.param[i]);
    s.param[P_VOICE]=V_POLY; s.param[P_AMODE]=s.param[P_CHRD]=0;
    return s;
}
static void cb_patch_name(char *name)
{
    name[0]=0;
    if(cb_source_name[0]) { cb_text_copy(name,cb_source_name,13); return; }
    if(cb_user_slot && cb_user_used(cb_user_slot-1)) up_name(cb_user_slot-1,name);
}
static uint8_t cb_patch_browse(int16_t delta)
{
    uint16_t choices[288]; uint32_t i,n=0; int32_t at=-1;
    const engine_t *e=ENGINES[trk[0].eng_req];
    for(i=0;i<e->npresets;i++) if(!e->presets[i].mono) {
        if(!cb_user_slot && i==trk[0].preset) at=(int32_t)n;
        choices[n++]=(uint16_t)i;
    }
    for(i=0;i<UP_SLOTS;i++) if(cb_user_used(i) && up_rec(i)->engine==trk[0].eng_req) {
        if(cb_user_slot==i+1) at=(int32_t)n;
        choices[n++]=(uint16_t)(256+i);
    }
    if(!n) return 0;
    at=(at+delta)%(int32_t)n; if(at<0) at+=(int32_t)n;
    if(choices[at]<256) cb_factory(trk[0].eng_req,(uint8_t)choices[at]);
    else {
        uint8_t k=(uint8_t)(choices[at]-256); cb_sound_t s=cb_user_sound(k);
        cb_output_sound(&s); cb_user_slot=k+1; cb_fx_saved();
    }
    return 1;
}
void cb_platform_patch_boot(void)
{
    uint32_t b;
    cb_patch_pending=cb_patch_done=cb_patch_confirm=0;
    for(b=0;b<2;b++) up_bank_check(b,cb_store_read((uint8_t)(CB_STORE_PATCH0+b),&up_bank[b],sizeof up_bank[b]));
    if(cb_user_slot && !cb_user_used(cb_user_slot-1)) cb_user_slot=0;
}
/* Main-loop flash I/O; publication is a short control lock, never a flash write
 * in the ISR. The immutable request stays separate from edits during the wait. */
void cb_platform_patch_service(uint8_t allowed)
{
    uint8_t k; uint32_t f; int rc;
    if(!allowed || !cb_patch_pending || cb_patch_done) return;
    k=cb_patch_destination;
    cb_patch_stage=up_bank[k/UP_PER_BANK];
    cb_patch_stage.magic=UP_BANK_MAGIC; cb_patch_stage.rsize=sizeof(up_rec_t); cb_patch_stage.nslot=UP_PER_BANK;
    cb_patch_stage.r[k%UP_PER_BANK]=cb_patch_request;
    rc=cb_store_write((uint8_t)(CB_STORE_PATCH0+k/UP_PER_BANK),&cb_patch_stage,sizeof cb_patch_stage);
    f=cb_platform_lock();
    if(!rc) up_bank[k/UP_PER_BANK]=cb_patch_stage;
    cb_patch_result=rc?CB_IO_ERROR:CB_OK;
    cb_patch_pending=0; cb_patch_done=1;
    cb_platform_unlock(f);
}
static void cb_patch_autoname(up_rec_t *r)
{
    char e[20],source[24],name[13],suffix[5]; uint32_t n,i,j,len; uint8_t duplicate;
    cb_platform_names(e,source);
    for(n=2;n<1000;n++) {
        fmt_int(suffix,(int32_t)n); len=str_len(suffix);
        memset(name,0,sizeof name);
        for(i=0;i<11-len && source[i];i++) name[i]=source[i];
        while(i && name[i-1]==' ') i--;
        name[i++]=' '; for(j=0;j<len;j++) name[i++]=suffix[j];
        duplicate=0;
        for(j=0;j<UP_SLOTS;j++) if(cb_user_used(j)) {
            char existing[13]; up_name(j,existing);
            if(str_len(existing)==str_len(name) && !memcmp(existing,name,str_len(name))) { duplicate=1; break; }
        }
        if(!duplicate) break;
    }
    memcpy(r->name,name,12);
}
static void cb_patch_save_request(void)
{
    uint32_t i; cb_settings_t capture=cb_settings;
    if(cb_patch_pending || cb_patch_done) return;
    if(!cb_patch_confirm) {
        cb_patch_destination=cb_user_slot ? cb_user_slot-1 : 0;
        if(!cb_user_slot) {
            for(i=0;i<UP_SLOTS;i++) if(!up_used(i)) { cb_patch_destination=(uint8_t)i; break; }
        }
        if(up_used(cb_patch_destination)) { cb_patch_confirm=1; return; }
    }
    cb_patch_confirm=0;
    cb_platform_capture(&capture);
    memset(&cb_patch_request,0,sizeof cb_patch_request);
    cb_patch_request.used=UP_USED; cb_patch_request.ver=UP_VER;
    cb_patch_request.engine=capture.sound.engine; cb_patch_request.np=P_COUNT;
    if(cb_user_slot) memcpy(cb_patch_request.name,up_rec(cb_user_slot-1)->name,12);
    else cb_patch_autoname(&cb_patch_request);
    for(i=0;i<P_COUNT;i++) up_set_value(&cb_patch_request,i,capture.sound.param[i]);
    cb_patch_pending=1;
}

static uint8_t cb_patch_bank_valid(const uint8_t *p,uint32_t n)
{
    return n==CB_PATCH_BANK_SIZE && cb_get32(p)==UP_BANK_MAGIC && cb_get16(p+4)==sizeof(up_rec_t) && cb_get16(p+6)==UP_PER_BANK;
}
static void cb_patch_bank_publish(uint8_t object,const uint8_t *p,uint32_t n)
{
    uint32_t f=cb_platform_lock();
    uint8_t b=object-CB_STORE_PATCH0;
    memcpy(&up_bank[b],p,n); up_bank_check(b,(int)n);
    cb_platform_unlock(f);
}

/* A bounded read-only browser window. The same factory/user ordering as the
 * loader; no storage access or audition/selection side effects in this path. */
static void cb_patch_snapshot(cb_screen_t *s)
{
    uint16_t choices[288]; unsigned i,n=0,start; int at=-1;
    const engine_t *e=ENGINES[trk[0].eng_req];
    if(s->view!=CB_VIEW_SOUND || !s->sound_browser) return;
    if(s->sound_browser==2) {
        n=sizeof CB_ENGINES;at=cb_engine_index;
        for(i=0;i<n;i++) choices[i]=CB_ENGINES[i];
    } else {
        for(i=0;i<e->npresets;i++) if(!e->presets[i].mono) {
            if(!cb_user_slot && i==trk[0].preset) at=(int)n;
            choices[n++]=(uint16_t)i;
        }
        for(i=0;i<UP_SLOTS;i++) if(cb_user_used(i) && up_rec(i)->engine==trk[0].eng_req) {
            if(cb_user_slot==i+1) at=(int)n;
            choices[n++]=(uint16_t)(256+i);
        }
    }
    if(at<0) at=0;
    start=at<2?0:(unsigned)at-2;
    if(n>5 && start>n-5) start=n-5;
    s->sound_row_count=(uint8_t)(n<5?n:5);s->sound_row_selected=(uint8_t)(at-(int)start);
    for(i=0;i<s->sound_row_count;i++) {
        unsigned c=choices[start+i];s->sound_row_user[i]=0;
        if(s->sound_browser==2) cb_text_copy(s->sound_rows[i],ENGINES[c]->name,24);
        else if(c<256) cb_text_copy(s->sound_rows[i],e->presets[c].name,24);
        else {char name[13];up_name(c-256,name);cb_text_copy(s->sound_rows[i],name,24);s->sound_row_user[i]=1;}
    }
}
