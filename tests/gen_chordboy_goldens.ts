/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Run from this repo with the web original's vite-node:
 * CHORDBOY_WEB=/absolute/path/chordboy /absolute/path/chordboy/node_modules/.bin/vite-node --root /absolute/path/chordboy tests/gen_chordboy_goldens.ts > tests/chordboy_goldens.h
 * Set CHORDBOY_WEB when the original is elsewhere. This never modifies the web original. */
import {resolve} from 'node:path';
const web=resolve(process.env.CHORDBOY_WEB || '../chordboy');
const {buildChord,invertChord}=await import(`${web}/src/lib/chordBuilder.ts`);
const {applyVoicingStyle,applySpread}=await import(`${web}/src/lib/voicingTransforms.ts`);
const modifiers=[[],['minor'],['dom7'],['minor','dom7'],['maj7'],['minor','maj7'],['sus4'],['half-dim'],['9'],['minor','9'],['dom7','9'],['minor','dom7','9'],['maj7','9'],['minor','maj7','9'],['sus4','dom7','9'],['diminished','dom7']];
const styles=['close','drop2','drop3','rootless-a','rootless-b','shell','quartal','upper-struct'];
const roots=[0,17,53,60,79,115,127];
console.log(`/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ChordBoy contributors
 * Generated from the web original; tests/gen_chordboy_goldens.ts.
 * Hash includes count + voiced MIDI notes for spread 0..3, inversion 0..4. */
static const int CB_GOLD_ROOTS[7] = {0, 17, 53, 60, 79, 115, 127};
static const uint32_t CB_GOLD[7][16][8] = {`);
for(const root of roots) {
 console.log('    {');
 for(let mask=0;mask<16;mask++) {
  const hashes=[];
  for(let style=0;style<8;style++) {
   let hash=2166136261;
   for(let spread=0;spread<4;spread++) for(let inv=0;inv<5;inv++) {
    const chord=buildChord('C',modifiers[mask],{octave:4});
    chord.notes=chord.notes.map((n:number)=>Math.min(127,Math.max(0,n+root-60)));
    const voiced=invertChord(applySpread(applyVoicingStyle(chord,styles[style]),spread),inv);
    const notes=Array.from(new Set<number>(voiced.map((n:number)=>Math.min(127,Math.max(0,n))))).sort((a,b)=>a-b);
    for(const n of [notes.length,...notes]) hash=Math.imul(hash^n,16777619)>>>0;
   }
   hashes.push('0x'+hash.toString(16).toUpperCase().padStart(8,'0')+'u');
  }
  console.log('        {'+hashes.join(', ')+'},');
 }
 console.log('    },');
}
console.log('};');
