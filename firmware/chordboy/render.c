/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * New ChordBoy renderer. The only raster storage is Felucca's DMA canvas.
 * Coordinates are screen-global; cv_oy clips primitives to the current strip. */
#include "art.h"
#include "options.c"
#define CB_BG RGB(10,10,15)
#define CB_PANEL RGB(18,18,26)
#define CB_RAISED RGB(34,34,46)
#define CB_BLUE RGB(74,158,255)
#define CB_SELECTED RGB(59,130,246)
#define CB_LIGHT RGB(96,165,250)
#define CB_WARM RGB(255,104,76)
#define CB_MINT RGB(189,244,210)
#define CB_WHITE RGB(255,255,255)
#define CB_GREY RGB(139,145,163)
#define CB_STRIP_H 32
#define CB_STRIPS 8
#define CB_MASCOT_X 156
#define CB_MASCOT_Y 46
/* Soft RGB light, sampled once per 2x2 cell. Only keys/history live in RAM;
 * the 65-entry quadratic table and 64-entry orbit table stay in flash. */
static const uint8_t cb_atm_notes[12][3]={
    {255,51,51},{255,102,34},{255,153,0},{255,204,0},{255,255,51},{51,255,51},
    {0,255,204},{51,153,255},{102,51,255},{153,51,255},{255,51,204},{255,51,153}
};
static const uint8_t cb_atm_rest[3][3]={{255,104,76},{189,244,210},{233,182,94}};
static const int8_t cb_atm_sine[64]={0,12,25,37,49,60,71,81,90,98,106,112,117,122,125,126,127,126,125,122,117,112,106,98,90,81,71,60,49,37,25,12,0,-12,-25,-37,-49,-60,-71,-81,-90,-98,-106,-112,-117,-122,-125,-126,-127,-126,-125,-122,-117,-112,-106,-98,-90,-81,-71,-60,-49,-37,-25,-12};
static const uint16_t cb_atm_weight[65]={256,248,240,233,225,218,210,203,196,189,182,176,169,163,156,150,144,138,132,127,121,116,110,105,100,95,90,86,81,77,72,68,64,60,56,53,49,46,42,39,36,33,30,28,25,23,20,18,16,14,12,11,9,8,6,5,4,3,2,2,1,1,0,0,0};
typedef struct { uint32_t time;uint16_t bloom; } cb_atm_key_t;
static cb_atm_key_t cb_atm_keys[CB_STRIPS];
static uint32_t cb_atm_changed_at;
static uint16_t cb_atm_signature;
static unsigned cb_atm_palette(const cb_screen_t *s,uint8_t rgb[3][3])
{
    unsigned i,n=0,bits=0;uint8_t pc[12];
    for(i=0;i<s->preview.count;i++) bits|=1u<<(s->preview.note[i]%12);
    for(i=0;i<12;i++) if(bits&(1u<<i)) pc[n++]=(uint8_t)i;
    for(i=0;i<3;i++) memcpy(rgb[i],n?cb_atm_notes[pc[i==0?0:i==1?(n-1)/2:n-1]]:cb_atm_rest[i],3);
    return bits|((unsigned)!!s->active<<12);
}
/* Strip k's clock advances in 480 ms steps, offset by k * 60 ms, so stagger
 * boundaries are 60 ms apart and only one strip ever moves per boundary.
 * 32-bit only: the target has no 64-bit division helpers. */
static uint32_t cb_atm_time(uint32_t ms,unsigned k)
{ uint32_t t=ms+k*60u; return t-t%480u; }
static unsigned cb_atm_bloom(uint32_t t,unsigned motion)
{
    int32_t age=(int32_t)(t-cb_atm_changed_at);
    if(!motion || age>=900) return 256;
    return 256u+(unsigned)(900-(age>0?age:0))*154u/900u;
}
static uint16_t cb_atm_pixel(const unsigned rgb[3],unsigned d)
{
    unsigned r=(rgb[0]+d*512u)>>11,g=(rgb[1]+d*256u)>>10,b=(rgb[2]+d*512u)>>11;
    return swap16((uint16_t)(((r>31?31:r)<<11)|((g>63?63:g)<<5)|(b>31?31:b)));
}
static void cb_atm_draw(const cb_screen_t *s,const uint8_t *rgb,uint32_t t,unsigned bloom)
{
    static const int bx[]={52,196,124},by[]={176,60,108},radius[]={150,118,84};
    static const int period[]={11000,17000,23000},drift[]={12,10,14};
    /* ceil(64 * 2^24 / radius^2): one multiply replaces each cell's divide. */
    static const unsigned reciprocal[]={47722,77115,152175};
    int cx[3],cy[3],remaining[3],x,y;unsigned peak[3][3],i,c;
    for(i=0;i<3;i++) {
        unsigned p=(t%(uint32_t)period[i])*64u/(uint32_t)period[i]&63u;
        cx[i]=bx[i]+(s->motion?cb_atm_sine[p]*drift[i]/127:0);
        cy[i]=by[i]+(s->motion?cb_atm_sine[(p+16)&63u]*drift[i]/127:0);
        /* Q8 light: K=100/255, A=1 or 115/256, bloom=1..410/256. */
        for(c=0;c<3;c++) peak[i][c]=(unsigned)rgb[i*3+c]*100u*(s->active?256u:115u)*bloom/65280u;
    }
    for(y=0;y<(int)cv_h;y+=2) {
        for(i=0;i<3;i++) {int dy=y-cv_oy+1-cy[i];remaining[i]=radius[i]*radius[i]-dy*dy;}
        for(x=0;x<(int)cv_w;x+=2) {
            unsigned light[3]={0,0,0},v[3];
            for(i=0;i<3;i++) if(remaining[i]>0 && x+1>cx[i]-radius[i] && x+1<cx[i]+radius[i]) {
                int dx=x+1-cx[i],d=dx*dx;
                if(d<remaining[i]) {
                    unsigned index=(unsigned)(d+radius[i]*radius[i]-remaining[i])*reciprocal[i]>>24;
                    unsigned w=cb_atm_weight[index];
                    for(c=0;c<3;c++) light[c]+=peak[i][c]*w>>8;
                }
            }
            if(!(light[0]|light[1]|light[2])) continue;
            /* CB_BG's actual RGB565 channels are all 8/255. Bayer 0,2 / 3,1. */
            for(c=0;c<3;c++) v[c]=2048u+light[c];
            cv_px[y*cv_w+x]=cb_atm_pixel(v,0);cv_px[y*cv_w+x+1]=cb_atm_pixel(v,2);
            cv_px[(y+1)*cv_w+x]=cb_atm_pixel(v,3);cv_px[(y+1)*cv_w+x+1]=cb_atm_pixel(v,1);
        }
    }
}
static const char *const cb_voicing_labels[]={"Close","Drop 2","Drop 3","Root A","Root B","Shell","Quartal","Upper"};
static const char *const cb_rate_labels[]={"1/4","1/4T","1/8","1/8T","1/16","1/16T","1/32","1/32T"};
static const char *const cb_pattern_labels[]={"UP","DOWN","UP-DOWN","RANDOM","AS PLAYED","REPEAT"};
static const char *const cb_dir_labels[]={"UP","DOWN","ALT"};
static const char *const cb_pitch_labels[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static unsigned cb_glyph(uint8_t c) { return c==0xB7?CB_FONT_DOT:c==0x85?CB_FONT_ELL:c>=32&&c<=126?c-32:'?'-32; }
static int cb_text_width(const char *s,int scale)
{
    int w=0; while(*s) { unsigned g=cb_glyph((uint8_t)*s++); w+=((CB_FONT_SPAN[g]>>3)+1)*scale; }
    return w?w-scale:0;
}
static void cb_text(int x,int y,const char *s,int scale,uint16_t ink)
{
    while(*s) {
        unsigned g=cb_glyph((uint8_t)*s++), l=CB_FONT_SPAN[g]&7, w=CB_FONT_SPAN[g]>>3,r,c;
        for(r=0;r<9;r++) for(c=0;c<w;c++)
            if(CB_FONT[g][r] & (16u>>(c+l))) cv_rect(x+(int)c*scale,y+(int)r*scale,scale,scale,ink);
        x+=(w+1)*scale;
    }
}
/* Keep player-facing text at its chosen size; ellipsize whole glyphs. */
static void cb_fit_fixed(int x,int y,int width,const char *s,int scale,uint16_t ink)
{
    char short_text[64]; unsigned n=0;
    if(cb_text_width(s,scale)<=width) { cb_text(x,y,s,scale,ink);return; }
    while(s[n] && n<sizeof short_text-2) {
        short_text[n]=s[n];short_text[n+1]=(char)0x85;short_text[n+2]=0;
        if(cb_text_width(short_text,scale)>width) break;
        n++;
    }
    short_text[n]=(char)0x85;short_text[n+1]=0;
    cb_text(x,y,short_text,scale,ink);
}
/* Compact secondary fields may still fall back by whole pixel scales. */
static void cb_fit(int x,int y,int width,const char *s,int scale,uint16_t ink)
{
    while(scale>1 && cb_text_width(s,scale)>width) scale--;
    cb_fit_fixed(x,y,width,s,scale,ink);
}
static void cb_center(int x,int y,int width,const char *s,int scale,uint16_t ink)
{
    while(scale>1 && cb_text_width(s,scale)>width) scale--;
    if(cb_text_width(s,scale)>width) cb_fit(x,y,width,s,scale,ink);
    else cb_text(x+(width-cb_text_width(s,scale))/2,y,s,scale,ink);
}
static void cb_number(char *s,int n,const char *suffix)
{
    unsigned l; fmt_int(s,n);l=str_len(s);cb_text_copy(s+l,suffix,24-l);
}
static void cb_note_name(char *s,unsigned note)
{
    unsigned n;cb_text_copy(s,cb_pitch_labels[note%12],8);n=str_len(s);fmt_int(s+n,(int)note/12-1);
}
static void cb_frame(int x,int y,int w,int h,uint16_t ink)
{
    cv_rect(x+2,y,w-4,1,ink);cv_rect(x,y+2,1,h-4,ink);
    cv_rect(x+w-1,y+2,1,h-4,ink);cv_rect(x+2,y+h-1,w-4,1,ink);
    cv_rect(x+1,y+1,1,1,ink);cv_rect(x+w-2,y+1,1,1,ink);
    cv_rect(x+1,y+h-2,1,1,ink);cv_rect(x+w-2,y+h-2,1,1,ink);
}
static void cb_header(const char *title,const char *right)
{
    cv_rect(0,0,240,20,CB_PANEL);cb_text(8,6,title,1,CB_MINT);
    cb_fit(91,6,141,right,1,CB_GREY);cv_rect(8,19,224,1,CB_RAISED);
}
static unsigned cb_index(const uint8_t *p,unsigned k) { return k&1?p[k/2]&15:p[k/2]>>4; }
/* Read flash nibbles directly and submit horizontal colour runs to the strip.
 * Transparent index zero never overwrites the composed background. */
static void cb_sprite(int x,int y,int w,int h,int scale,const uint8_t *p,const uint16_t *pal)
{
    int row,lo=(-cv_oy-y)/scale,hi=((int)cv_h-cv_oy-y+scale-1)/scale;
    if(lo<0) lo=0;if(hi>h) hi=h;
    for(row=lo;row<hi;row++) {
        int c=0;
        while(c<w) { int start=c;unsigned ink=cb_index(p,row*w+c++);
            while(c<w && cb_index(p,row*w+c)==ink) c++;
            if(ink) cv_rect(x+start*scale,y+row*scale,(c-start)*scale,scale,pal[ink]);
        }
    }
}
static const uint8_t *cb_sprite_frame(unsigned f) { return f==1?CB_BLINK:f==2?CB_PLAY:f==3?CB_BOB:CB_IDLE; }
static void cb_gauge(int x,int y,int w,int value,int min,int max,uint16_t ink)
{
    int i,n=max>min?(value-min)*10/(max-min):0;
    if(n<0)n=0;if(n>10)n=10;
    for(i=0;i<10;i++) cv_rect(x+i*w/10,y,w/10-2,4,i<n?ink:CB_RAISED);
}
static void cb_splash(void)
{
    const uint8_t *ys[]={CB_ORBIT_0_Y,CB_ORBIT_1_Y,CB_ORBIT_2_Y};
    const uint8_t *xs[]={CB_ORBIT_0_X,CB_ORBIT_1_X,CB_ORBIT_2_X};
    const int rx[]={99,86,71},ry[]={64,54,45};
    const uint16_t colours[]={CB_BLUE,CB_RAISED,CB_MINT};
    int k,x,y,g,r,c;
    /* S02's integer orbit curves, drawn both ways so steep edges stay connected. */
    for(k=0;k<3;k++) {
        for(x=-rx[k];x<=rx[k];x++) { y=ys[k][x<0?-x:x];cv_rect(120+x,117-y,1,2,colours[k]);cv_rect(120+x,117+y,1,2,colours[k]); }
        for(y=-ry[k];y<=ry[k];y++) { x=xs[k][y<0?-y:y];cv_rect(120-x,117+y,2,1,colours[k]);cv_rect(120+x,117+y,2,1,colours[k]); }
    }
    cv_rect(29,80,8,8,CB_WARM);cv_rect(205,139,6,6,CB_MINT);cv_rect(170,58,4,4,CB_BLUE);
    cb_sprite(73,54,CB_SPLASH_PLAYER_W,CB_SPLASH_PLAYER_H,2,CB_SPLASH_PLAYER,CB_SPLASH_PLAYER_PAL);
    for(g=0;g<8;g++) for(r=0;r<8;r++) for(c=0;c<6;c++)
        if(CB_SPLASH_LOGO[g*8+r]&(32>>c)) cv_rect(37+g*21+c*3,14+r*3,3,3,CB_WHITE);
    /* S02 captions keep the voted six-pixel monospace pitch. */
    { const char *lines[]={CHORDBOY_VERSION,"POCKET CHORD MACHINE"};int i;
      for(i=0;i<2;i++) { const char *s=lines[i];int xx=(240-(int)str_len(s)*6+1)/2;
        while(*s) { char ch[2]={*s++,0};cb_text(xx,i?218:201,ch,1,i?CB_MINT:CB_WHITE);xx+=6; } }
    }
}
typedef struct { char root[3];const char *quality;int root_scale,quality_scale,width; } cb_chord_layout_t;
static cb_chord_layout_t cb_chord_layout(const char *name)
{
    cb_chord_layout_t l;unsigned n=1;
    if(name[1]=='#'||name[1]=='b') n=2;
    l.root[0]=name[0];l.root[1]=n==2?name[1]:0;l.root[2]=0;l.quality=name+n;
    l.root_scale=6;l.quality_scale=2;
    for(;;) {
        l.width=cb_text_width(l.root,l.root_scale)+4+cb_text_width(l.quality,l.quality_scale);
        if(l.width<=140) break;
        if(l.root_scale>3) l.root_scale--;else if(l.quality_scale>1) l.quality_scale--;else break;
    }
    return l;
}
static int cb_piano_base(const cb_screen_t *s)
{
    unsigned i;int first=s->preview.count?s->preview.note[0]:s->physical_root;
    for(i=0;i<128;i++) if(s->owned_pitch_bits[i/8]&(1u<<(i%8))) {first=(int)i;break;}
    first=first/12*12;return first>104?96:first;
}
static unsigned cb_piano_owned(const cb_screen_t *s,unsigned n)
{ return n<128 && !!(s->owned_pitch_bits[n/8]&(1u<<(n%8))); }
static unsigned cb_piano_overflow(const cb_screen_t *s,int base)
{
    unsigned i;
    for(i=0;i<128;i++) if(cb_piano_owned(s,i) && ((int)i<base || (int)i>=base+24))return 1;
    for(i=0;i<s->preview.count;i++) if(s->preview.note[i]<base || s->preview.note[i]>=base+24)return 1;
    return 0;
}
static void cb_piano(const cb_screen_t *s)
{
    static const uint8_t white[]={0,2,4,5,7,9,11},black[]={1,3,6,8,10},pos[]={1,2,4,5,6};
    int base=cb_piano_base(s),o,i;
    for(o=0;o<2;o++) {
        for(i=0;i<7;i++) cv_rect(8+(o*7+i)*16,223,15,16,cb_piano_owned(s,base+o*12+white[i])?CB_MINT:CB_GREY);
        for(i=0;i<5;i++) cv_rect(8+(o*7+pos[i])*16-5,223,9,10,cb_piano_owned(s,base+o*12+black[i])?CB_BLUE:CB_PANEL);
    }
    if(cb_piano_overflow(s,base)) {
        cv_rect(228,210,4,7,CB_WARM);cv_rect(232,212,3,3,CB_WARM);cv_rect(235,213,2,1,CB_WARM);
    }
}
static void cb_ledger(const cb_screen_t *s)
{
    /* The complete selected chord, including octaves; no pitch-class folding.
     * 8 x "C#-1" at six-pixel pitch is bounded by 224 pixels. */
    unsigned i;int x=8;char n[8];
    for(i=0;i<s->preview.count;i++) {
        cb_note_name(n,s->preview.note[i]);cb_text(x,211,n,1,s->active?CB_MINT:CB_GREY);x+=cb_text_width(n,1)+8;
    }
}
static void cb_performance(const cb_screen_t *s,unsigned frame)
{
    char b[24],key[8];unsigned k;cb_chord_layout_t l=cb_chord_layout(s->chord_name);
    static const char *const chips[]={"FX","SEL","ENV","LFO"},*const mods[]={"m","b7","M7","9"},*const knobs[]={"OCT","SPRD","INV","VOIC"};
    uint16_t chord_ink=s->active?CB_WHITE:CB_GREY;
    cb_text_copy(b,s->bank_origin,sizeof b);if(s->bank_modified || s->bank_dirty) {unsigned n=str_len(b);b[n]='*';b[n+1]=0;}
    cb_header("CHORDBOY",b);
    cb_fit(8,26,142,s->preset_name,cb_text_width(s->preset_name,2)<=142?2:1,CB_WHITE);cb_fit(158,26,74,s->engine_name,1,CB_LIGHT);
    cb_text(8,49,l.root,l.root_scale,chord_ink);
    cb_text(12+cb_text_width(l.root,l.root_scale),49,l.quality,l.quality_scale,chord_ink);
    cb_note_name(key,s->physical_root);cb_text(8,99,"KEY",1,CB_GREY);cb_text(28,99,key,1,CB_LIGHT);
    if(s->bank_dirty) cv_rect(53,100,3,3,CB_WARM);
    cb_number(b,s->preview.count," NOTES");cb_text(8,114,b,1,CB_GREY);
    cb_text(88,114,s->active?(s->latch?"LATCH":"LIVE"):"READY",1,s->active?CB_MINT:CB_GREY);
    if(s->seq_playing) {
        char step[8];fmt_int(step,s->seq_pos+1);
        cb_text(88,99,"SEQ",1,CB_WARM);cb_text(110,99,step,1,CB_WHITE);
    }
    for(k=0;k<4;k++) {
        int x=8+k*35;uint8_t on=!!(s->memory.modifiers&(1u<<k));
        cv_rect(x,130,32,25,on?CB_SELECTED:CB_PANEL);cb_center(x,133,32,chips[k],1,on?CB_WHITE:CB_GREY);
        cb_center(x,144,32,mods[k],1,on?CB_WHITE:CB_LIGHT);
    }
    if(s->mode!=CB_MODE_OFF) {
        const char *mode=s->mode==CB_MODE_ARP?"ARP":s->mode==CB_MODE_STRUM?"STRUM":"NONE";
        uint16_t ink=s->mode==CB_MODE_ARP?CB_BLUE:CB_WARM;
        cb_frame(8,159,38,12,ink);cb_center(9,162,36,mode,1,ink);
        if(s->mode==CB_MODE_ARP) {
            cb_text(51,159,cb_rate_labels[s->arp.rate%8],1,ink);
            cb_fit(85,159,63,cb_pattern_labels[s->arp.pattern%6],1,ink);
            cb_number(b,s->arp.gate_percent,"%");cb_text(51,169,b,1,ink);cb_number(b,s->arp.octaves," OCT");cb_text(93,169,b,1,ink);
        } else if(s->mode==CB_MODE_STRUM) {
            cb_number(b,s->strum.interval_ms," MS");cb_text(51,159,b,1,ink);cb_text(110,159,cb_dir_labels[s->strum.direction%3],1,ink);
            cb_number(b,s->strum.human_percent,"%");cb_text(51,169,b,1,ink);cb_text(93,169,s->strum.let_ring?"RING":"DRY",1,ink);
        } else { cb_text(51,159,"SILENT",1,ink);cb_text(51,169,"SELECT STRUMS",1,ink); }
    } else { cb_number(b,s->bpm," BPM");cb_text(8,164,b,1,CB_LIGHT); }
    cb_sprite(CB_MASCOT_X,CB_MASCOT_Y,CB_SPRITE_W,CB_SPRITE_H,2,cb_sprite_frame(frame),CB_PAL);
    for(k=0;k<4;k++) {
        int x=8+k*56;char tag[3]={'K',(char)('1'+k),0};
        cv_rect(x,182,54,23,CB_PANEL);cb_text(x+2,185,tag,1,CB_BLUE);cb_text(x+17,185,knobs[k],1,CB_GREY);
        if(k==3) cb_text_copy(b,cb_voicing_labels[s->memory.voicing%8],sizeof b);
        else fmt_int(b,k==0?s->memory.octave:k==1?s->memory.spread:s->memory.inversion);
        cb_center(x,196,54,b,1,CB_WHITE);
    }
    cb_ledger(s);cb_piano(s);
}
static void cb_params(const cb_screen_t *s)
{
    unsigned k;int arp=s->view==CB_VIEW_ARP_PARAMS;char vals[4][24];int raw[4],max[4];
    const char *const a[]={"RATE","PATTERN","GATE","RANGE"},*const t[]={"SPEED","DIR","HUMAN","RING"};
    uint16_t ink=arp?CB_BLUE:CB_WARM;
    cb_header("CHORDBOY",arp?"HOLD ARP / OCT+":"HOLD OCT-");cb_text(8,32,arp?"ARPEGGIATOR":"STRUM",2,ink);
    cb_fit(8,63,151,s->chord_name,3,CB_WHITE);cb_sprite(190,35,38,63,1,CB_PLAY,CB_PAL);
    if(arp) {
        cb_text_copy(vals[0],cb_rate_labels[s->arp.rate%8],24);cb_text_copy(vals[1],cb_pattern_labels[s->arp.pattern%6],24);
        cb_number(vals[2],s->arp.gate_percent,"%");cb_number(vals[3],s->arp.octaves," OCT");
        raw[0]=s->arp.rate;max[0]=7;raw[1]=s->arp.pattern;max[1]=5;raw[2]=s->arp.gate_percent;max[2]=200;raw[3]=s->arp.octaves;max[3]=3;
    } else {
        cb_number(vals[0],s->strum.interval_ms," MS");cb_text_copy(vals[1],cb_dir_labels[s->strum.direction%3],24);
        cb_number(vals[2],s->strum.human_percent,"%");cb_text_copy(vals[3],s->strum.let_ring?"ON":"OFF",24);
        raw[0]=s->strum.interval_ms;max[0]=1000;raw[1]=s->strum.direction;max[1]=2;raw[2]=s->strum.human_percent;max[2]=100;raw[3]=s->strum.let_ring;max[3]=1;
    }
    for(k=0;k<4;k++) { int x=8+k*56;char tag[3]={'K',(char)('1'+k),0};
        cv_rect(x,107,54,83,CB_PANEL);cb_center(x,115,54,tag,1,ink);cb_center(x,133,54,arp?a[k]:t[k],1,CB_GREY);
        cb_center(x+2,154,50,vals[k],2,CB_WHITE);cb_gauge(x+3,179,50,raw[k],0,max[k],ink);
    }
    cb_center(8,207,224,arp?"RELEASE ARP/OCT TO PLAY":"RELEASE OCT TO PLAY",1,ink);cb_center(8,226,224,"K1 - K4: TURN TO SHAPE",1,CB_GREY);
}
static void cb_options(const cb_screen_t *s)
{
    unsigned index=s->option_index%CB_OPT_COUNT,i,start=index<2?0:index>CB_OPT_COUNT-3?CB_OPT_COUNT-5:index-2;char v[24];const char *value=v;
    cb_header("OPTIONS",s->settings_dirty?"SETTINGS *":"CHORDBOY");
    if(index==CB_OPT_ABOUT) {
        unsigned p=s->about_index%10;cb_text(8,36,"ABOUT",2,CB_WHITE);
        cb_fit(8,82,224,cb_about[p][0],2,CB_MINT);cb_fit(8,117,224,cb_about[p][1],1,CB_WHITE);
        cb_fit(8,141,224,cb_about[p][2],1,CB_GREY);cb_text(8,193,"K1: CREDITS PAGES",1,CB_BLUE);
    } else {
        for(i=0;i<5;i++) {int y=29+i*26;unsigned n=start+i;
            cv_rect(8,y,224,24,n==index?CB_SELECTED:CB_PANEL);cb_fit_fixed(15,y+3,210,cb_option_labels[n],2,n==index?CB_WHITE:CB_GREY);
        }
        switch(index) {
        case CB_OPT_BARE:value=s->bare_key?"NOTE":"CHORD";break;
        case CB_OPT_RESET:value="major, Close";break;
        case CB_OPT_VELOCITY:fmt_int(v,s->velocity);break;
        case CB_OPT_MIDI_OUT:value=s->midi_out==3?"MATRIX":s->midi_out==2?"PATCHBOY":s->midi_out?"ON":"OFF";break;
        case CB_OPT_MIDI_CHANNEL:
            if(s->midi_out==3){value="ROUTING";break;}
            fmt_int(v,s->midi_channel+1);
            if(s->midi_out==2){unsigned l=str_len(v);v[l]='-';fmt_int(v+l+1,(int32_t)((s->midi_channel+7u)%16u+1u));}
            break;
        case CB_OPT_MIDI_IN:if(s->midi_in_channel==16)value="OMNI";else fmt_int(v,s->midi_in_channel+1);break;
        case CB_OPT_CLOCK:value=s->clock_source==0?"INTERNAL":s->clock_source==1?"USB":"TRS";break;
        case CB_OPT_SPLASH:value=s->atmosphere?"ON":"OFF";break;
        default:value=s->motion?"ON":"OFF";break;
        }
        cb_center(8,168,224,value,cb_text_width(value,3)<=224?3:2,CB_WHITE);
        cb_center(8,224,224,index==CB_OPT_RESET?(s->reset_armed?"OCT+ AGAIN TO RESET":"OCT+ TWICE: RESET KEY"):
            index==CB_OPT_MIDI_CHANNEL && s->midi_out==3?"OCT+: EDIT ROUTING":"SELECT ITEM / K1 VALUE / HOME",1,index==CB_OPT_RESET?CB_WARM:CB_BLUE);
    }
    if(index==CB_OPT_ABOUT) cb_text(8,227,"HOME: BACK",1,CB_GREY);
}
static void cb_four_values(const char labels[4][12],const char values[4][20],const int16_t raw[4],const int16_t lo[4],const int16_t hi[4])
{
    unsigned i;for(i=0;i<4;i++) {int y=74+i*35;char k[3]={'K',(char)('1'+i),0};
        cv_rect(8,y,224,33,CB_PANEL);cb_text(12,y+7,k,1,CB_BLUE);cb_fit_fixed(30,y+4,94,labels[i],2,CB_GREY);
        cb_fit_fixed(128,y+1,98,values[i],cb_text_width(values[i],3)<=98?3:2,CB_WHITE);
        cb_gauge(30,y+29,196,raw[i],lo[i],hi[i],CB_BLUE);
    }
}
static void cb_fx(const cb_screen_t *s)
{
    char title[24];cb_header("FX",s->engine_name);cb_fit(8,28,224,s->preset_name,1,CB_GREY);
    cb_text_copy(title,s->fx_title,sizeof title);if(s->fx_page>=3 && s->settings_dirty) {unsigned n=str_len(title);title[n]='*';title[n+1]=0;}
    cb_fit(8,46,224,title,2,CB_WHITE);
    cb_four_values(s->fx_labels,s->fx_values,s->fx_raw,s->fx_min,s->fx_max);
    cb_text(8,223,s->fx_page>=3?"SELECT PAGE / HOLD SAVE / HOME":"SELECT PAGE / EDIT UNDO / SAVE / HOME",1,CB_GREY);
    if(str_eq(s->fx_prompt,"SAVE: WAITING FOR QUIET")) {cv_rect(8,223,224,9,CB_BG);cb_text(8,223,s->fx_prompt,1,CB_WARM);}
}
static unsigned cb_send_notice(const cb_screen_t *s)
{ return s->message[0]=='K' && s->message[1]>='1' && s->message[1]<='4' && s->message[2]==' '; }
static void cb_sound(const cb_screen_t *s)
{
    const char *kind=s->sound_browser==2?"ENGINES":s->sound_browser==1?"PATCHES":"EDITOR";
    cb_header(kind,s->engine_name);
    if(!s->sound_browser) {
        cb_fit(8,30,224,s->engine_name,2,CB_MINT);
        cb_fit(8,55,224,s->preset_name,1,CB_GREY);cb_four_values(s->sound_labels,s->sound_values,s->sound_raw,s->sound_min,s->sound_max);
        cb_text(8,226,"K1-4 ENVELOPE / SAVE KEEP / HOME",1,CB_GREY);
    } else {
        unsigned i;
        for(i=0;i<s->sound_row_count && i<5;i++) {
            char name[24];int y=30+i*34,selected=i==s->sound_row_selected,modified=selected && s->sound_browser==1 && s->sound_modified;
            cb_text_copy(name,s->sound_rows[i],sizeof name);
            cv_rect(8,y,224,32,selected?CB_SELECTED:CB_PANEL);
            cb_text(13,y+12,s->sound_browser==2?">":s->sound_row_user[i]?"U":"F",1,selected?CB_WHITE:CB_BLUE);
            cb_fit_fixed(26,y+7,modified?188:200,name,2,selected?CB_WHITE:CB_GREY);
            if(modified) {int w=cb_text_width(name,2);cb_text(28+(w<188?w:188),y+7,"*",2,CB_WHITE);}
        }
        if(s->sound_browser==1 && s->toast && cb_send_notice(s)) cb_fit_fixed(8,214,224,s->message,2,CB_WHITE);
        else cb_text(8,225,s->sound_browser==2?"GLO+PRESETS / HOLD SEL: BANKS / HOME":"K1-4 SENDS / HOLD FX: EFFECTS / HOME",1,CB_BLUE);
    }
}
static void cb_banks(const cb_screen_t *s)
{
    unsigned i;char b[24];cb_header("BANKS",s->bank_pending?"WAITING FOR QUIET":"SELECT: BROWSE");
    cb_fit(8,25,224,s->bank_origin,1,CB_MINT);
    for(i=0;i<s->bank_row_count && i<5;i++) {
        unsigned n=s->bank_row_start+i;int y=36+i*32;int selected=n==s->bank_index;
        cv_rect(8,y,224,30,selected?CB_SELECTED:CB_PANEL);
        cb_text(14,y+21,n<CB_FACTORY_COUNT?"F":"U",1,selected?CB_WHITE:CB_BLUE);
        cb_number(b,n<CB_FACTORY_COUNT?n+1:n-CB_FACTORY_COUNT+1,"");cb_text(24,y+21,b,1,selected?CB_WHITE:CB_GREY);
        cb_fit_fixed(14,y+2,212,s->bank_rows[i],2,selected?CB_WHITE:CB_GREY);
        cb_text(44,y+21,n<CB_FACTORY_COUNT?"FACTORY":s->bank_row_state[i]==2?"USER / CORRUPT":s->bank_row_state[i]?"USER / STORED":"USER / EMPTY",1,selected?CB_WHITE:s->bank_row_state[i]==2?CB_WARM:CB_GREY);
    }
    cb_text(8,201,"PLAY: LOAD / HOLD SAVE: STORE",1,CB_BLUE);
    cb_text(8,214,s->bank_can_undo?"REC: CLEAR / ARP: UNDO LOAD":"REC: CLEAR / NO LOAD TO UNDO",1,CB_GREY);
    cb_fit(8,227,224,s->message,1,CB_MINT);
}
static const char *const cb_seq_rate_labels[]={"1/4","1/8","1/16"};
static void cb_sequence(const cb_screen_t *s)
{
    char b[32],n[8];unsigned i,len=s->seq_length?s->seq_length:1;
    cb_header("SEQUENCE",s->seq_armed?(s->seq_playing?"REC / PLAYING":"REC / STEP EDIT"):(s->seq_playing?"PLAYING":"STOPPED"));
    cb_number(b,(int)len," STEPS");cb_text(8,27,b,1,CB_WHITE);
    cb_text(84,27,cb_seq_rate_labels[s->seq_rate%3],1,CB_LIGHT);
    cb_number(b,s->bpm," BPM");cb_text(140,27,b,1,CB_GREY);
    for(i=0;i<64;i++) {
        int x=8+(int)(i%16)*14,y=42+(int)(i/16)*22;uint8_t v=s->seq_steps[i];
        uint16_t ink=i>=len?CB_BG:v<CB_PAD_COUNT?CB_SELECTED:CB_RAISED;
        if(s->seq_playing && i==s->seq_pos) ink=CB_WARM;
        cv_rect(x,y,13,18,ink);
        if(i<len && v==CB_SEQ_TIE) cv_rect(x,y+7,13,4,i==s->seq_pos && s->seq_playing?CB_WHITE:CB_LIGHT);
        if(i<len && i%4==0 && ink==CB_RAISED) cv_rect(x+5,y+15,3,1,CB_GREY); /* beat marks */
        if(i==s->seq_cursor) cb_frame(x-1,y-1,15,20,CB_WHITE);
    }
    fmt_int(n,s->seq_cursor+1);cb_text_copy(b,"STEP ",sizeof b);cb_text_copy(b+5,n,sizeof b-5);
    cb_text(8,134,b,1,CB_GREY);cb_fit(60,130,172,s->seq_cursor_name,2,CB_WHITE);
    cb_text(8,158,"K1 LENGTH / K2 RATE / SELECT STEP",1,CB_GREY);
    if(s->seq_armed && !s->seq_playing) {
        cb_text(8,174,"KEY: WRITE CHORD",1,CB_BLUE);cb_text(8,188,"OCT-: REST / OCT+: TIE",1,CB_BLUE);
    } else if(s->seq_armed) {
        cb_text(8,174,"PLAY KEYS TO RECORD",1,CB_BLUE);cb_text(8,188,"HOLD A KEY TO TIE",1,CB_BLUE);
    } else {
        cb_text(8,174,"REC: RECORD / PLAY: START",1,CB_BLUE);cb_text(8,188,"HOLD REC TWICE: CLEAR",1,CB_GREY);
    }
    cb_text(8,204,"PLAY: START / STOP  HOME: BACK",1,CB_GREY);
    cb_fit(8,227,224,s->message,1,CB_MINT);
}
static void cb_routing(const cb_screen_t *s)
{
    unsigned d,v;char b[8];
    cb_header("ROUTING","MIDI OUT MATRIX");
    cb_text(8,26,"DEST",1,CB_GREY);cb_text(44,26,"CH",1,CB_GREY);cb_text(78,26,"VOICES 1-8",1,CB_GREY);
    for(d=0;d<CB_ROUTE_COUNT;d++) {
        int y=38+(int)d*19;uint8_t sel=d==s->route_dest;const cb_route_t *r=&s->route[d];
        cv_rect(8,y,224,17,sel?CB_SELECTED:CB_PANEL);
        b[0]='D';b[1]=(char)('1'+d);b[2]=0;cb_text(14,y+5,b,1,sel?CB_WHITE:CB_BLUE);
        fmt_int(b,r->channel+1);cb_text(44,y+5,b,1,r->voices?CB_WHITE:CB_GREY);
        for(v=0;v<CB_MAX_NOTES;v++) {
            int x=78+(int)v*19;uint8_t on=(r->voices>>v)&1u;
            cv_rect(x,y+3,15,11,on?CB_MINT:CB_RAISED);
            if(sel && v==s->route_cursor) cb_frame(x-2,y+1,19,15,CB_WHITE);
        }
    }
    cb_text(8,194,"SELECT: DEST  K1: CHANNEL",1,CB_BLUE);
    cb_text(8,208,"K2: VOICE  K3: ON/OFF  SAVE HOLD: KEEP",1,CB_GREY);
    cb_fit(8,227,224,"HOME: BACK  ARP/STRUM ARE GLOBAL",1,CB_GREY);
}
static void cb_dialog(const char *title,const char *line,const char *hint)
{
    cv_rect(10,65,220,145,CB_PANEL);cb_frame(10,65,220,145,CB_WARM);
    cb_fit(20,85,200,title,2,CB_WHITE);cb_fit(20,116,200,line,1,CB_GREY);cb_fit(20,177,200,hint,1,CB_WARM);
}
static void cb_scene(const cb_screen_t *s,unsigned splash,unsigned frame)
{
    if(splash || s->view==CB_VIEW_IDLE) {cb_splash();return;}
    switch(s->view) {
    case CB_VIEW_PERFORMANCE:cb_performance(s,frame);break;
    case CB_VIEW_ARP_PARAMS:case CB_VIEW_STRUM_PARAMS:cb_params(s);break;
    case CB_VIEW_OPTIONS:cb_options(s);break;
    case CB_VIEW_FX:cb_fx(s);break;
    case CB_VIEW_SOUND:cb_sound(s);break;
    case CB_VIEW_BANKS:cb_banks(s);break;
    case CB_VIEW_SEQ:cb_sequence(s);break;
    case CB_VIEW_ROUTING:cb_routing(s);break;
    default:cb_header("CHORDBOY","SYSTEM");cb_dialog("CHORDBOY",s->message,"HOME: BACK");break;
    }
    if(s->fx_confirm) cb_dialog(s->fx_confirm==1?"OVERWRITE PATCH?":"DISCARD EDITS?",s->fx_prompt,s->fx_confirm==1?"SAVE: YES / HOME: CANCEL":"PRESETS: YES / HOME: CANCEL");
    else if(s->view==CB_VIEW_BANKS && s->bank_confirm) cb_dialog(s->bank_confirm==CB_BANK_STORE?"OVERWRITE BANK?":"CLEAR BANK?",s->bank_name,s->bank_confirm==CB_BANK_STORE?"HOLD SAVE AGAIN / HOME: CANCEL":"REC AGAIN / HOME: CANCEL");
    else if(s->view==CB_VIEW_SEQ && s->seq_clear_armed) cb_dialog("CLEAR SEQUENCE?","All steps become rests.","HOLD REC AGAIN / HOME: CANCEL");
    else if(s->view==CB_VIEW_OPTIONS && s->reset_armed) cb_dialog("RESET THIS KEY?","major, Close","OCT+ AGAIN / HOME: CANCEL");
    else if(s->toast && !cb_send_notice(s) && s->view!=CB_VIEW_BANKS && s->view!=CB_VIEW_SEQ) {
        cv_rect(10,104,220,49,CB_PANEL);cb_frame(10,104,220,49,CB_WARM);
        cb_center(19,121,202,s->message,2,CB_WHITE);
    }
}
/* Cache only the coherent state and strip fingerprints, never raster pixels.
 * Pixel hashes suppress DMA for state fields that don't affect a given strip.
 * Sprite-only changes compose precisely their differing rows' strips. */
static cb_screen_t cb_draw_previous;
static uint32_t cb_strip_hash[CB_STRIPS][2];
static uint8_t cb_draw_valid,cb_draw_frame,cb_draw_splash;
static uint32_t cb_notice_at;
static uint32_t cb_draw_dma_count,cb_draw_dma_bytes,cb_draw_strip_mask;
static unsigned cb_anim_frame(const cb_screen_t *s,uint32_t ms)
{
    if(!s->motion) return cb_draw_valid?cb_draw_frame:0;
    if(s->active) return (ms/220u)&1u?3:2;
    return ms%3200u>=3060u?1:0;
}
static void cb_render(const cb_screen_t *snapshot,unsigned splash,uint32_t ms,unsigned force)
{
    cb_screen_t s=*snapshot;unsigned frame,k,atm,atm_dirty=0,signature;int changed;
    uint8_t palette[3][3];cb_atm_key_t keys[CB_STRIPS];
    if(!cb_draw_valid || !str_eq(s.message,cb_draw_previous.message) || s.notice_id!=cb_draw_previous.notice_id) cb_notice_at=ms;
    s.toast=s.message[0] && !str_eq(s.message,CHORDBOY_VERSION) && ms-cb_notice_at<1500u;
    s.revision=0;frame=cb_anim_frame(&s,ms);cb_draw_strip_mask=0;
    changed=!cb_draw_valid || memcmp(&s,&cb_draw_previous,sizeof s) || splash!=cb_draw_splash;
    atm=!splash && s.view==CB_VIEW_PERFORMANCE && s.atmosphere;
    signature=cb_atm_palette(&s,palette);
    if(!cb_draw_valid || signature!=cb_atm_signature) cb_atm_changed_at=ms;
    cb_atm_signature=(uint16_t)signature;
    for(k=0;k<CB_STRIPS;k++) {
        uint32_t t=s.motion?cb_atm_time(ms,k):0;
        keys[k].time=t;keys[k].bloom=(uint16_t)cb_atm_bloom(t,s.motion);
        if(atm && (keys[k].time!=cb_atm_keys[k].time || keys[k].bloom!=cb_atm_keys[k].bloom)) atm_dirty|=1u<<k;
    }
    if(!force && !changed && frame==cb_draw_frame && !atm_dirty) return;
    for(k=0;k<CB_STRIPS;k++) {
        unsigned i,n,h=240-k*CB_STRIP_H<CB_STRIP_H?240-k*CB_STRIP_H:CB_STRIP_H;
        uint32_t a=2166136261u,b=5381u;
        if(!force && !changed && !(atm_dirty&(1u<<k))) {
            int r,lo=63,hi=0;const uint8_t *p=cb_sprite_frame(frame),*q=cb_sprite_frame(cb_draw_frame);
            if(splash || s.view!=CB_VIEW_PERFORMANCE) continue;
            for(r=0;r<63;r++) if(memcmp(p+r*19,q+r*19,19)) {if(lo==63)lo=r;hi=r+1;}
            if((int)(k*CB_STRIP_H+h)<=CB_MASCOT_Y+lo*2 || (int)(k*CB_STRIP_H)>=CB_MASCOT_Y+hi*2)continue;
        }
        cv_begin(240,h,CB_BG);cv_oy=-(int)(k*CB_STRIP_H);
        if(atm) cb_atm_draw(&s,palette[0],s.motion?cb_atm_time(ms,k):0,keys[k].bloom);
        cb_scene(&s,splash,frame);
        n=240*h;for(i=0;i<n;i++) {a=(a^cv_px[i])*16777619u;b=((b<<5)+b)^cv_px[i];}
        if(force || !cb_draw_valid || a!=cb_strip_hash[k][0] || b!=cb_strip_hash[k][1]) {
            cv_blit(0,k*CB_STRIP_H);cb_draw_dma_count++;cb_draw_dma_bytes+=n*2;cb_draw_strip_mask|=1u<<k;
        }
        cb_strip_hash[k][0]=a;cb_strip_hash[k][1]=b;
    }
    for(k=0;k<CB_STRIPS;k++) cb_atm_keys[k]=keys[k];
    cv_oy=0;cb_draw_previous=s;cb_draw_frame=(uint8_t)frame;cb_draw_splash=(uint8_t)splash;cb_draw_valid=1;
}
static uint32_t cb_splash_at,cb_last_input_at;
static uint8_t cb_splash_running,cb_display_started;
static void cb_display_input(uint32_t now) {cb_splash_running=0;cb_last_input_at=now;}
static void cb_draw(uint32_t start)
{
    cb_screen_t s;unsigned i,owned=0;cb_app_screen(&s);
    for(i=0;i<16;i++) owned|=s.owned_pitch_bits[i];
    if(start && !cb_display_started) {cb_splash_at=fm1_ms;cb_last_input_at=fm1_ms;cb_splash_running=cb_display_started=1;}
    if(cb_splash_running && fm1_ms-cb_splash_at>=1200u) cb_splash_running=0;
    if(!s.active && !owned && s.view==CB_VIEW_PERFORMANCE && fm1_ms-cb_last_input_at>=60000u) s.view=CB_VIEW_IDLE;
    cb_render(&s,cb_splash_running,fm1_ms,0);
}
