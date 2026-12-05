/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
/* Desired values are saved/displayed exactly; the DSP approaches continuous
 * parameters one descriptor unit per control block (max 92 ms full sweep).
 * Felucca owns insert wet/type fades, reverb model switching and all DSP. */
static const uint8_t cb_fx_ids[9]={P_ITYPE,P_IA,P_IB,P_IC,P_IMIX,P_DIST,P_CHOR,P_DLY,P_REV};
static const uint8_t cb_fx_global_ids[9]={G_DTIME,G_DFDBK,G_DCOLOR,G_DMIX,G_CRATE,G_CDEPTH,G_RTYPE,G_RSIZE,G_RDAMP};
static const uint8_t cb_fx_rows[6][4]={{P_ITYPE,P_IA,P_IB,P_IC},{P_IMIX,255,255,255},
    {P_DIST,P_CHOR,P_DLY,P_REV},{G_CRATE,G_CDEPTH,255,255},
    {G_DTIME,G_DFDBK,G_DCOLOR,G_DMIX},{G_RTYPE,G_RSIZE,G_RDAMP,255}};
static const char *const cb_fx_titles[]={"INSERT","INSERT MIX","SENDS","GLOBAL CHORUS","GLOBAL DELAY","GLOBAL REVERB"};
static int16_t cb_fx_target[9],cb_fx_original[9],cb_fx_global_target[G_COUNT];
static uint8_t cb_fx_page=2,cb_fx_global_ready;
static int16_t cb_env_original[4];
static void cb_fx_loaded(void)
{
    uint32_t i;
    for(i=0;i<9;i++) cb_fx_original[i]=cb_fx_target[i]=trk[0].p[cb_fx_ids[i]];
    for(i=0;i<4;i++) cb_env_original[i]=trk[0].p[P_ATK+i];
    cb_user_slot=0; cb_source_name[0]=0; cb_patch_confirm=cb_discard_confirm=0;
}
static void cb_fx_saved(void) { unsigned i;for(i=0;i<4;i++)cb_env_original[i]=trk[0].p[P_ATK+i];memcpy(cb_fx_original,cb_fx_target,sizeof cb_fx_original); }
static uint8_t cb_fx_modified(void) { unsigned i;for(i=0;i<4;i++)if(cb_env_original[i]!=trk[0].p[P_ATK+i])return 1;return memcmp(cb_fx_original,cb_fx_target,sizeof cb_fx_original)!=0; }
static void cb_fx_live(const cb_sound_t *s)
{
    uint32_t i;
    for(i=0;i<9;i++) cb_fx_target[i]=s->param[cb_fx_ids[i]];
}
static void cb_fx_global_live(const cb_settings_t *s)
{
    uint32_t i;
    if(!cb_fx_global_ready) { memcpy(cb_fx_global_target,song.g,sizeof song.g); cb_fx_global_ready=1; }
    for(i=0;i<9;i++) cb_fx_global_target[cb_fx_global_ids[i]]=s->global[cb_fx_global_ids[i]];
}
static void cb_fx_globals_restored(const cb_settings_t *s)
{
    (void)s; memcpy(cb_fx_global_target,song.g,sizeof song.g); cb_fx_global_ready=1;
}
static void cb_fx_capture(cb_settings_t *s)
{
    uint32_t i;
    for(i=0;i<9;i++) s->sound.param[cb_fx_ids[i]]=cb_fx_target[i];
    s->sound.fx_origin_valid=1; s->sound.user_slot=cb_user_slot;
    memcpy(s->sound.fx_original,cb_fx_original,sizeof cb_fx_original);
    memset(s->sound.source_name,0,sizeof s->sound.source_name);
    { char e[20],name[24]; cb_platform_names(e,name); cb_text_copy(s->sound.source_name,name,sizeof s->sound.source_name); }
    if(cb_fx_global_ready) for(i=0;i<9;i++) s->global[cb_fx_global_ids[i]]=cb_fx_global_target[cb_fx_global_ids[i]];
}
static void cb_fx_restored(const cb_sound_t *s)
{
    uint32_t i;
    for(i=0;i<4;i++) cb_env_original[i]=trk[0].p[P_ATK+i];
    for(i=0;i<9;i++) cb_fx_target[i]=s->param_count>cb_fx_ids[i]?s->param[cb_fx_ids[i]]:trk[0].p[cb_fx_ids[i]];
    if(s->fx_origin_valid) {
        memcpy(cb_fx_original,s->fx_original,sizeof cb_fx_original);
        cb_user_slot=s->user_slot; cb_text_copy(cb_source_name,s->source_name,sizeof cb_source_name);
    }
}
static int16_t cb_fx_glide(int16_t from,int16_t to) { return from<to?from+1:from>to?from-1:from; }
static void cb_fx_smooth(void)
{
    uint32_t i;
    for(i=0;i<9;i++) {
        uint8_t p=cb_fx_ids[i];
        trk[0].p[p]=i==0?cb_fx_target[i]:cb_fx_glide(trk[0].p[p],cb_fx_target[i]);
    }
    if(cb_fx_global_ready) {
        /* Fade delay return before moving its synced read tap; no discontinuity
         * from jumping between unrelated samples of a ringing delay. */
        uint8_t moving=song.g[G_DTIME]!=cb_fx_global_target[G_DTIME];
        song.g[G_DMIX]=cb_fx_glide(song.g[G_DMIX],moving?0:cb_fx_global_target[G_DMIX]);
        if(moving && !song.g[G_DMIX]) song.g[G_DTIME]=cb_fx_global_target[G_DTIME];
        for(i=1;i<9;i++) {
            uint8_t g=cb_fx_global_ids[i];
            if(g!=G_DMIX) song.g[g]=g==G_RTYPE?cb_fx_global_target[g]:cb_fx_glide(song.g[g],cb_fx_global_target[g]);
        }
    }
}
void cb_platform_fx_page(int16_t d)
{
    cb_fx_page=cb_wrap((int32_t)cb_fx_page+d,6); cb_patch_confirm=0;
}
static const param_desc_t *cb_fx_desc(uint8_t k)
{
    uint8_t p=cb_fx_rows[cb_fx_page][k];
    if(p==255) return 0;
    return cb_fx_page>=3?&GP[p]:p>=P_IA && p<=P_IC?ins_desc(cb_fx_target[0],p-P_IA):&TP[p];
}
void cb_platform_fx_edit(uint8_t knob,int16_t detents)
{
    cb_settings_t s=cb_settings; const param_desc_t *d; uint8_t p;
    if(knob>=4 && knob<8) {
        p=P_ATK+knob-4; d=&TP[p];
        trk[0].p[p]=(int16_t)clamp((int32_t)trk[0].p[p]+detents,d->min,d->max);
        cb_patch_confirm=cb_discard_confirm=0; return;
    }
    if(knob>=4 || !(d=cb_fx_desc(knob))) return;
    cb_patch_confirm=cb_discard_confirm=0; cb_platform_capture(&s); p=cb_fx_rows[cb_fx_page][knob];
    if(cb_fx_page>=3) {
        s.global[p]=(int16_t)clamp((int32_t)s.global[p]+detents,d->min,d->max);
        cb_settings.global_count=s.global_count;
        memcpy(cb_settings.global,s.global,sizeof s.global);
        cb_fx_global_edit=1; cb_output_globals(&s); cb_fx_global_edit=0;
        cb_snapshot.settings_dirty=1;
    } else {
        s.sound.param[p]=(int16_t)clamp((int32_t)s.sound.param[p]+detents,d->min,d->max);
        s.sound.live_fx=1; cb_output_sound(&s.sound);
    }
}
void cb_platform_fx_send(uint8_t knob,int16_t detents)
{
    static const char *const names[]={"DISTORTION","CHORUS","DELAY","REVERB"};
    uint8_t page=cb_fx_page;unsigned n;
    if(knob>=4) return;
    cb_fx_page=2;cb_platform_fx_edit(knob,detents);cb_fx_page=page;
    cb_snapshot.message[0]='K';cb_snapshot.message[1]=(char)('1'+knob);cb_snapshot.message[2]=' ';
    cb_text_copy(cb_snapshot.message+3,names[knob],sizeof cb_snapshot.message-3);
    n=str_len(cb_snapshot.message);cb_snapshot.message[n++]=' ';fmt_int(cb_snapshot.message+n,cb_fx_target[5+knob]);
    cb_snapshot.notice_id++;
}
void cb_platform_fx_values(int16_t v[4]) { memcpy(v,cb_fx_target+5,4*sizeof *v); }
void cb_platform_fx_action(uint8_t action)
{
    if(action==0) cb_patch_confirm=cb_discard_confirm=0;
    else if(action==1) {
        cb_sound_t s={0}; uint32_t i;
        s.engine=trk[0].eng_req; s.preset=trk[0].preset; s.param_count=P_COUNT;
        memcpy(s.param,trk[0].p,P_COUNT*sizeof *s.param);
        for(i=0;i<9;i++) s.param[cb_fx_ids[i]]=cb_fx_original[i];
        s.live_fx=1; cb_output_sound(&s); cb_patch_confirm=cb_discard_confirm=0;
        cb_text_copy(cb_snapshot.message,"FX UNDONE",sizeof cb_snapshot.message);cb_snapshot.notice_id++;
    } else cb_patch_save_request();
}
void cb_platform_fx_snapshot(cb_screen_t *s)
{
    uint32_t i; cb_settings_t capture=cb_settings;
    cb_platform_capture(&capture);
    if(cb_patch_done) {
        cb_patch_done=0;
        cb_text_copy(cb_snapshot.message,cb_patch_result==CB_OK?"USER PATCH SAVED":"USER PATCH SAVE FAILED",sizeof cb_snapshot.message);
        if(cb_patch_result==CB_OK && trk[0].eng_req==cb_patch_request.engine) {
            for(i=0;i<P_COUNT;i++) {
                if(capture.sound.param[i]!=up_value(&cb_patch_request,i)) break;
            }
            if(i==P_COUNT) { cb_user_slot=cb_patch_destination+1; cb_source_name[0]=0; cb_fx_saved(); }
        }
    }
    for(i=0;i<4;i++) {
        const param_desc_t *d=&TP[P_ATK+i]; const char *unit;
        cb_text_copy(s->sound_labels[i],d->label,sizeof s->sound_labels[i]);
        s->sound_raw[i]=trk[0].p[P_ATK+i]; s->sound_min[i]=d->min; s->sound_max[i]=d->max;
        param_format(d,s->sound_raw[i],s->sound_values[i],&unit);
        { unsigned n=str_len(s->sound_values[i]); cb_text_copy(s->sound_values[i]+n,unit,sizeof s->sound_values[i]-n); }
    }
    cb_patch_snapshot(s);
    s->fx_page=cb_fx_page; s->sound_modified=cb_fx_modified(); s->user_slot=cb_user_slot;
    s->fx_confirm=cb_patch_confirm?1:cb_discard_confirm?2:0;
    s->fx_save_slot=cb_patch_destination+1;
    cb_text_copy(s->fx_title,cb_fx_titles[cb_fx_page],sizeof s->fx_title);
    cb_text_copy(s->fx_prompt,cb_discard_confirm?"DISCARD EDITS? PRESETS / HOME":cb_patch_confirm?"SAVE: OVERWRITE? HOME: CANCEL":cb_patch_pending?"SAVE: WAITING FOR QUIET":cb_snapshot.message,sizeof s->fx_prompt);
    if(cb_patch_confirm) {
        char prompt[]="OVERWRITE U00? SAVE / HOME";
        prompt[11]=(char)('0'+(cb_patch_destination+1)/10);
        prompt[12]=(char)('0'+(cb_patch_destination+1)%10);
        cb_text_copy(s->fx_prompt,prompt,sizeof s->fx_prompt);
    }
    for(i=0;i<4;i++) {
        const param_desc_t *d=cb_fx_desc((uint8_t)i); uint8_t p=cb_fx_rows[cb_fx_page][i];
        cb_text_copy(s->fx_labels[i],d?d->label:"-",sizeof s->fx_labels[i]);
        if(d) {
            int16_t value=cb_fx_page>=3?capture.global[p]:capture.sound.param[p];
            s->fx_raw[i]=value; s->fx_min[i]=d->min; s->fx_max[i]=d->max;
            const char *unit;
            param_format(d,value,s->fx_values[i],&unit);
            { uint32_t n=str_len(s->fx_values[i]);
              cb_text_copy(s->fx_values[i]+n,unit,sizeof s->fx_values[i]-n); }
        } else {
            s->fx_raw[i]=s->fx_min[i]=s->fx_max[i]=0;
            cb_text_copy(s->fx_values[i],"-",sizeof s->fx_values[i]);
        }
    }
    if(s->sound_modified) {
        uint32_t n=str_len(s->preset_name);
        if(n+1<sizeof s->preset_name) { s->preset_name[n]='*'; s->preset_name[n+1]=0; }
    }
}

uint8_t cb_platform_browse_ready(int16_t delta,uint8_t engine)
{
    (void)delta; (void)engine;
    if(!cb_fx_modified()) return 1;
    if(cb_discard_confirm) { cb_discard_confirm=0; return 1; }
    cb_discard_confirm=1; return 0;
}
