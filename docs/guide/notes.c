/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors */
#include <stdio.h>
#include "../../firmware/chordboy/chord_core.h"
/* Actual 0.5 core output; no parallel musical implementation in the guide. */
int main(void) {
    unsigned q,v,i; cb_pad_memory_t m={0}; cb_notes_t n; char name[24];
    putchar('[');
    for(q=0;q<16;q++) {
        m.modifiers=q; cb_chord_name(60,q,name,sizeof name);
        printf("%s{\"name\":\"%s\",\"notes\":[",q?",":"",name);
        for(v=0;v<8;v++) {
            m.voicing=v;
            if(cb_chord_build(60,&m,0,&n)!=CB_OK) return 1;
            printf("%s[",v?",":"");
            for(i=0;i<n.count;i++) printf("%s%u",i?",":"",n.note[i]);
            putchar(']');
        }
        printf("]}");
    }
    puts("]"); return 0;
}
