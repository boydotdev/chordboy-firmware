/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Actual composed firmware + simulated LCD. No legacy renderer fixtures. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#define CB_CUSTOM_STORE 1
#define main chordboy_capture_main
#include "../web/emu/chordboy_web.c"
#undef main
static uint8_t patch_store[2][CB_PATCH_BANK_SIZE],patch_valid[2];
int cb_store_read(uint8_t o,void *p,uint32_t n) {
    if(o<CB_STORE_PATCH0 || o>CB_STORE_PATCH1 || !patch_valid[o-CB_STORE_PATCH0] || n<CB_PATCH_BANK_SIZE)return -1;
    memcpy(p,patch_store[o-CB_STORE_PATCH0],CB_PATCH_BANK_SIZE);return CB_PATCH_BANK_SIZE;
}
int cb_store_write(uint8_t o,const void *p,uint32_t n) {
    if(o<CB_STORE_PATCH0 || o>CB_STORE_PATCH1 || n!=CB_PATCH_BANK_SIZE)return -1;
    memcpy(patch_store[o-CB_STORE_PATCH0],p,n);patch_valid[o-CB_STORE_PATCH0]=1;return 0;
}
static uint16_t reference[240*240],before[240*240];
static const char *render_dir;
static void write_ppm(const char *name)
{
    char path[512];FILE *f;unsigned i;
    if(!render_dir) return;
    snprintf(path,sizeof path,"%s/%s.ppm",render_dir,name);f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n240 240\n255\n");
    for(i=0;i<240*240;i++) {uint16_t v=swap16(host_fb[i]);uint8_t rgb[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(rgb,1,3,f);}
    fclose(f);
}
static void capture(const char *name,cb_screen_t *s,unsigned splash,uint32_t ms)
{ cb_render(s,splash,ms,1);write_ppm(name); }
static void fixture_chord(cb_screen_t *s,unsigned root,unsigned mods,unsigned voicing,unsigned spread)
{
    unsigned i;s->view=CB_VIEW_PERFORMANCE;s->physical_root=root;s->memory=(cb_pad_memory_t){.modifiers=mods,.voicing=voicing,.spread=spread};
    assert(cb_chord_name(root,mods,s->chord_name,sizeof s->chord_name)==CB_OK);
    assert(cb_chord_build(root,&s->memory,0,&s->preview)==CB_OK);
    s->active=1;memset(s->owned_pitch_bits,0,16);
    for(i=0;i<s->preview.count;i++) s->owned_pitch_bits[s->preview.note[i]/8]|=1u<<(s->preview.note[i]%8);
}
static void same_as_full(cb_screen_t *s,unsigned splash,uint32_t ms)
{
    cb_render(s,splash,ms,0);memcpy(reference,host_fb,sizeof reference);
    cb_render(s,splash,ms,1);assert(!memcmp(reference,host_fb,sizeof reference));
}
static void layouts(cb_screen_t *s)
{
    unsigned root,mod,voice,spread,i,count=0;
    for(root=60;root<72;root++) for(mod=0;mod<16;mod++) for(voice=0;voice<8;voice++) {
        cb_chord_layout_t l;fixture_chord(s,root,mod,voice,0);l=cb_chord_layout(s->chord_name);
        assert(l.width<=140 && l.root_scale>=3 && l.root_scale<=6 && l.quality_scale>=1);
        assert(cb_text_width(cb_voicing_labels[voice],1)<=54);
        same_as_full(s,0,0);count++;
    }
    for(root=0;root<128;root++) for(spread=0;spread<4;spread++) {
        int base,overflow=0,width=0;fixture_chord(s,root,15,CB_QUARTAL,spread);base=cb_piano_base(s);
        for(i=0;i<128;i++) {unsigned j,owned=0;for(j=0;j<s->preview.count;j++)owned|=s->preview.note[j]==i;assert(cb_piano_owned(s,i)==owned);if(owned&&(i<(unsigned)base||i>=(unsigned)base+24))overflow=1;}
        assert(cb_piano_overflow(s,base)==overflow);
        for(i=0;i<s->preview.count;i++) {char n[8];cb_note_name(n,s->preview.note[i]);width+=cb_text_width(n,1)+8;}
        assert(width-8<=220);
        same_as_full(s,0,0);
    }
    printf("draw: %u quality/root/voicing layouts + 512 pitch-extreme/overflow layouts PASS\n",count);
}
static void piano_pixels(cb_screen_t *s)
{
    unsigned n,j;fixture_chord(s,60,0,0,0);
    for(n=60;n<84;n++) {
        static const uint8_t white[]={0,2,4,5,7,9,11},black[]={1,3,6,8,10},pos[]={1,2,4,5,6};
        memset(s->owned_pitch_bits,0,16);s->owned_pitch_bits[60/8]|=1u<<(60%8);s->owned_pitch_bits[n/8]|=1u<<(n%8);
        cb_render(s,0,0,1);assert(cb_piano_base(s)==60);
        for(j=0;j<14;j++)assert(swap16(host_fb[237*240+8+j*16+7])==((j==0||60+j/7*12+white[j%7]==n)?CB_MINT:CB_GREY));
        for(j=0;j<10;j++)assert(swap16(host_fb[225*240+8+(j/5*7+pos[j%5])*16])==((60+j/5*12+black[j%5]==n)?CB_BLUE:CB_PANEL));
    }
    s->active=0;memset(s->owned_pitch_bits,0,16);cb_render(s,0,0,1);
    assert(swap16(host_fb[237*240+15])==CB_GREY);
    fixture_chord(s,60,12,0,3);cb_render(s,0,0,1);assert(cb_piano_overflow(s,cb_piano_base(s)));
    assert(swap16(host_fb[213*240+235])==CB_WARM);
    puts("draw: 24-note piano pixel membership, released preview and overflow arrow PASS");
}
static void animation(cb_screen_t *s)
{
    unsigned x,y,count;fixture_chord(s,60,12,0,0);s->motion=1;s->atmosphere=0;
    cb_render(s,0,0,1);count=cb_draw_dma_count;cb_render(s,0,219,0);assert(cb_draw_dma_count==count);
    memcpy(before,host_fb,sizeof before);cb_render(s,0,220,0);
    assert(cb_draw_strip_mask==((1u<<1)|(1u<<2)|(1u<<3)));
    for(y=0;y<240;y++)for(x=0;x<240;x++)if(before[y*240+x]!=host_fb[y*240+x])assert(x>=156&&x<232&&y>=46&&y<128);
    same_as_full(s,0,220);count=cb_draw_dma_count;s->revision++;cb_render(s,0,221,0);assert(cb_draw_dma_count==count);
    s->motion=0;cb_render(s,0,221,0);count=cb_draw_dma_count;cb_render(s,0,5000,0);assert(cb_draw_dma_count==count);
    s->motion=1;s->active=0;memset(s->owned_pitch_bits,0,16);cb_render(s,0,3000,1);memcpy(before,host_fb,sizeof before);
    cb_render(s,0,3060,0);assert(cb_draw_strip_mask==(1u<<3));
    for(y=0;y<240;y++)for(x=0;x<240;x++)if(before[y*240+x]!=host_fb[y*240+x])assert(x>=156&&x<232&&y>=96&&y<110);
    same_as_full(s,0,3060);same_as_full(s,0,3200);
    puts("draw: 220ms bob (3 strips), 3.2s blink (1 strip), locality, revision-only ticks, Motion Off PASS");
}
static unsigned bits_set(unsigned n)
{ unsigned count=0;while(n) {count+=n&1u;n>>=1;}return count; }
static void atmosphere(cb_screen_t *s)
{
    unsigned i,k,count,total=0,drift=0,peak=0,px=0,py=0,tinted=0;uint8_t palette[3][3];
    const unsigned mascot=(1u<<1)|(1u<<2)|(1u<<3);
    fixture_chord(s,60,0,0,0);s->mode=CB_MODE_OFF;s->motion=0;s->atmosphere=0;
    cb_render(s,0,0,1);memcpy(before,host_fb,sizeof before);
    s->atmosphere=1;cb_render(s,0,0,0);count=0;
    for(i=0;i<240*240;i++) if(before[i]!=host_fb[i]) {assert(swap16(before[i])==CB_BG);count++;}
    assert(count>15000);tinted=count;
    /* Find the brightest exposed red background, excluding every UI pixel. */
    for(i=0;i<240*240;i++) if(swap16(before[i])==CB_BG) {
        unsigned v=swap16(host_fb[i]),r=(v>>11)*255/31;
        if(r>peak) {peak=r;px=i%240;py=i/240;}
    }
    assert(((int)px-52)*((int)px-52)+((int)py-176)*((int)py-176)<50*50);
    { unsigned v=swap16(host_fb[py*240+px]),g=((v>>5)&63)*255/63,b=(v&31)*255/31;
      assert(peak>g+30 && peak>b+30); }
    assert(cb_atm_palette(s,palette)==((1u<<0)|(1u<<4)|(1u<<7)|(1u<<12)));
    for(i=0;i<3;i++) assert(!memcmp(palette[i],cb_atm_notes[i==0?0:i==1?4:7],3));
    /* G octaves: a G-rooted chord with no lower pitch class after folding. */
    fixture_chord(s,67,0,0,0);s->preview=(cb_notes_t){2,{79,67}};
    cb_render(s,0,0,1);
    { unsigned v=swap16(host_fb[176*240+52]),r=(v>>11)*255/31,g=((v>>5)&63)*255/63,b=(v&31)*255/31;
      assert(b>r+40 && b>g+20); }
    s->preview=(cb_notes_t){4,{79,71,67,62}};cb_atm_palette(s,palette);
    assert(!memcmp(palette[0],cb_atm_notes[2],3) && !memcmp(palette[1],cb_atm_notes[7],3) && !memcmp(palette[2],cb_atm_notes[11],3));
    s->preview.count=0;cb_atm_palette(s,palette);assert(!memcmp(palette,cb_atm_rest,sizeof palette));
    /* Other pages and splash are independent of the atmosphere toggle. */
    for(i=0;i<2;i++) {
        s->view=i?CB_VIEW_PERFORMANCE:CB_VIEW_ARP_PARAMS;s->atmosphere=0;
        cb_render(s,i,0,1);memcpy(before,host_fb,sizeof before);
        s->atmosphere=1;cb_render(s,i,0,0);assert(!memcmp(before,host_fb,sizeof before));
    }
    fixture_chord(s,60,0,0,0);s->motion=1;cb_draw_valid=0;
    cb_render(s,0,0,1);count=cb_draw_dma_count;
    for(i=15;i<=3000;i+=15) {
        unsigned old_frame=cb_draw_frame,mask;
        cb_render(s,0,i,0);mask=cb_draw_strip_mask;
        assert(bits_set(mask&~mascot)<=1 && bits_set(mask)<=4);
        if(old_frame==cb_draw_frame) assert(bits_set(mask)<=1);
        total+=bits_set(mask);
        for(k=0;k<CB_STRIPS;k++) if(cb_atm_time(i,k)!=cb_atm_time(i-15,k)) drift++;
    }
    /* 50 stagger boundaries + 13 bob transitions x 3 strips = at most 89 DMA.
     * Overlap can only reduce it. No tick adds more than one atmosphere strip. */
    assert(drift==50 && total==cb_draw_dma_count-count && total<=89);
    printf("draw: Color Splash background-only %u pixels; <=1 extra strip/tick, %u/89 DMA in 3s (50 drift boundaries) PASS\n",tinted,total);
    for(i=0;i<8;i++) same_as_full(s,0,(uint32_t[]){0,59,60,479,480,915,1799,3000}[i]);
    fixture_chord(s,66,7,1,0);same_as_full(s,0,3015);same_as_full(s,0,3075);
    s->active=0;same_as_full(s,0,3090);same_as_full(s,0,3600);
    s->motion=0;cb_render(s,0,0,0);count=cb_draw_dma_count;
    for(i=15;i<=3000;i+=15) cb_render(s,0,i,0);
    assert(count==cb_draw_dma_count);
    puts("draw: atmosphere palette order/dedup/rest, red/blue, other pages/splash, purity/bloom, Motion Off zero DMA PASS");
}
static void screens(cb_screen_t *s)
{
    unsigned i,j;char name[48];s->atmosphere=s->motion=1;
    capture("splash",s,1,0);s->view=CB_VIEW_IDLE;capture("idle",s,0,0);
    fixture_chord(s,60,12,0,0);capture("performance-cmaj9",s,0,0);
    fixture_chord(s,66,7,1,0);capture("performance-fsharp-m7b5",s,0,0);
    fixture_chord(s,69,14,0,0);capture("performance-a9sus4",s,0,0);
    fixture_chord(s,66,13,4,0);capture("performance-fsharp-mmaj9",s,0,0);
    fixture_chord(s,60,12,0,3);s->bank_modified=s->bank_dirty=1;capture("performance-spread",s,0,0);
    s->bank_modified=s->bank_dirty=0;
    fixture_chord(s,62,10,0,0);s->mode=CB_MODE_ARP;capture("performance-arp",s,0,0);capture("performance-bob",s,0,220);
    s->view=CB_VIEW_ARP_PARAMS;capture("arp-params",s,0,0);
    fixture_chord(s,67,1,0,0);s->mode=CB_MODE_STRUM;capture("performance-strum",s,0,0);
    s->view=CB_VIEW_STRUM_PARAMS;capture("strum-params",s,0,0);
    s->view=CB_VIEW_PERFORMANCE;s->mode=CB_MODE_NONE;memset(s->owned_pitch_bits,0,16);capture("performance-none",s,0,0);
    s->mode=CB_MODE_OFF;s->active=0;capture("performance-ready",s,0,0);capture("performance-blink",s,0,3060);
    s->view=CB_VIEW_OPTIONS;s->option_index=CB_OPT_MOTION;capture("options",s,0,0);
    s->option_index=CB_OPT_RESET;s->reset_armed=1;capture("options-reset",s,0,0);s->reset_armed=0;
    s->option_index=CB_OPT_ABOUT;s->about_index=1;capture("credits",s,0,0);
    s->view=CB_VIEW_SOUND;s->sound_browser=0;capture("editor",s,0,0);
    s->sound_browser=1;cb_platform_fx_snapshot(s);capture("patch-browser",s,0,0);
    cb_platform_fx_send(3,1);cb_text_copy(s->message,cb_snapshot.message,sizeof s->message);s->notice_id=cb_snapshot.notice_id;
    capture("patch-sends",s,0,100);assert(cb_draw_previous.toast);
    cb_render(s,0,1599,0);assert(cb_draw_previous.toast);
    cb_render(s,0,1600,0);assert(!cb_draw_previous.toast);
    cb_text_copy(s->message,CHORDBOY_VERSION,sizeof s->message);
    s->sound_browser=2;cb_platform_fx_snapshot(s);capture("engine-browser",s,0,0);
    s->sound_browser=1;cb_patch_save_request();cb_platform_patch_service(1);cb_platform_fx_snapshot(s);
    cb_platform_names(s->engine_name,s->preset_name);cb_platform_fx_edit(0,1);cb_platform_fx_snapshot(s);assert(s->user_slot && s->sound_row_user[s->sound_row_selected]);capture("patch-user",s,0,0);
    s->view=CB_VIEW_FX;s->sound_modified=1;
    for(i=0;i<6;i++) {cb_platform_fx_page((int16_t)i-cb_fx_page);cb_platform_names(s->engine_name,s->preset_name);cb_platform_fx_snapshot(s);snprintf(name,sizeof name,"fx-%u",i);capture(name,s,0,0);}
    cb_text_copy(s->fx_prompt,"SAVE: WAITING FOR QUIET",48);capture("fx-save-pending",s,0,0);
    s->fx_confirm=1;cb_text_copy(s->fx_prompt,"OVERWRITE U01? SAVE / HOME",48);capture("fx-overwrite",s,0,0);
    s->fx_confirm=2;cb_text_copy(s->fx_prompt,"DISCARD FX? PRESETS AGAIN / HOME",48);capture("fx-discard",s,0,0);s->fx_confirm=0;
    fixture_chord(s,60,12,0,0);cb_text_copy(s->message,"PANIC",48);capture("panic",s,0,0);cb_text_copy(s->message,CHORDBOY_VERSION,48);
    s->view=CB_VIEW_BANKS;cb_bank_index=0;cb_bank_screen();
    s->bank_row_start=0;s->bank_row_count=5;s->bank_index=2;s->bank_factory=1;s->bank_occupied=1;
    for(i=0;i<5;i++){cb_text_copy(s->bank_rows[i],cb_factory_names[i],17);s->bank_row_state[i]=1;}
    cb_text_copy(s->bank_name,s->bank_rows[2],17);cb_text_copy(s->message,"HOLD SEL: BANKS / SEQ: SEQUENCE",48);capture("banks-factory",s,0,0);
    s->bank_row_start=10;s->bank_index=11;s->bank_factory=0;s->bank_can_undo=1;
    for(i=0;i<5;i++){cb_user_bank_name((uint8_t)i,s->bank_rows[i]);s->bank_row_state[i]=i==1?1:i==2?2:0;}
    cb_text_copy(s->bank_name,s->bank_rows[1],17);capture("banks-user",s,0,0);
    s->bank_index=12;s->bank_corrupt=1;s->bank_occupied=0;capture("banks-corrupt",s,0,0);
    s->bank_index=10;s->bank_corrupt=0;capture("banks-empty",s,0,0);
    s->bank_index=11;s->bank_confirm=CB_BANK_STORE;capture("banks-overwrite",s,0,0);
    s->bank_confirm=CB_BANK_CLEAR;capture("banks-clear",s,0,0);s->bank_confirm=0;
    cb_text_copy(s->message,"LOAD UNDONE",48);s->bank_can_undo=0;capture("banks-undo",s,0,0);
    cb_text_copy(s->message,CHORDBOY_VERSION,48);s->view=CB_VIEW_SEQ;s->seq_length=16;s->seq_cursor=2;
    for(i=0;i<64;i++) s->seq_steps[i]=i%4==0?7:i%4==1?CB_SEQ_TIE:CB_SEQ_REST;
    cb_text_copy(s->seq_cursor_name,"REST",sizeof s->seq_cursor_name);capture("sequence",s,0,0);
    s->view=CB_VIEW_ROUTING;s->route_dest=2;s->route_cursor=3;
    for(i=0;i<CB_ROUTE_COUNT;i++) s->route[i]=(cb_route_t){(uint8_t)i,(uint8_t)(1u<<i)};
    capture("routing",s,0,0);
    /* Every page, parameter, confirmation, held/released and animation transition
     * must equal a fresh full composition; random-ish deterministic state edits. */
    for(i=0;i<300;i++) {
        s->view=(cb_view_t)(i%10);s->fx_confirm=i%13==0?1:i%17==0?2:0;s->bank_confirm=i%19==0?CB_BANK_STORE:0;
        s->option_index=i%CB_OPT_COUNT;s->sound_browser=i%3;s->memory.modifiers=i%16;s->motion=(i%5)!=0;
        s->active=i&1;s->fx_raw[i%4]=(i*37)%128;s->bank_index=10+i%5;s->arp.pattern=i%6;
        for(j=0;j<16;j++) s->owned_pitch_bits[j]=(uint8_t)((i*17+j*3)%256);
        same_as_full(s,i%23==0,i*217);
    }
    puts("draw: all page/overlay transitions incremental == full PASS");
}
static void splash_input(void)
{
    uint32_t count;
    cb_display_started=cb_draw_valid=0;fm1_ms=0;cb_draw(1);assert(cb_draw_splash);
    count=cb_draw_dma_count;fm1_ms=1199;cb_draw(0);assert(cb_draw_splash&&cb_draw_dma_count==count);
    fm1_ms=1200;cb_draw(0);assert(!cb_draw_splash);
    cb_display_started=0;fm1_ms=0;cb_draw(1);web_keys(1u<<7);cb_panel_poll();cb_draw(0);assert(!cb_draw_splash);
    web_keys(0);cb_panel_poll();fm1_ms=60001;cb_draw(0);assert(cb_draw_previous.view==CB_VIEW_IDLE);
    web_enc(CB_ENC_SELECT,1);cb_panel_poll();cb_draw(0);assert(cb_draw_previous.view==CB_VIEW_PERFORMANCE);
    puts("draw: splash 1200ms / input skip / idle wake PASS");
}
int main(int argc,char **argv)
{
    cb_screen_t s;render_dir=argc>1?argv[1]:0;web_boot();cb_app_control(0,0);cb_app_screen(&s);
    assert(cb_text_width("K1-4 SENDS / HOLD FX: EFFECTS / HOME",1)<=224);
    assert(cb_text_width("GLO+PRESETS / HOLD SEL: BANKS / HOME",1)<=224);
    assert(cb_text_width("HOLD SEL: BANKS / SEQ: SEQUENCE",1)<=224);
    layouts(&s);piano_pixels(&s);animation(&s);atmosphere(&s);screens(&s);splash_input();
    printf("draw: screen snapshot %zu B; packed mascot %zu B; zero renderer framebuffer/heap\n",sizeof s,sizeof CB_IDLE+sizeof CB_BLINK+sizeof CB_PLAY+sizeof CB_BOB);
    return 0;
}
