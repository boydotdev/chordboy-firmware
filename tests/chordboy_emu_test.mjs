// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ChordBoy contributors
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
const {instance}=await WebAssembly.instantiate(fs.readFileSync('build/chordboy-emu/felucca.wasm'),{});
const ex=instance.exports;ex._initialize();ex.web_boot();
const image=()=>Buffer.from(new Uint8Array(ex.memory.buffer,ex.web_screen(),240*240*2));
const splash=image();for(let i=0;i<16;i++)ex.web_render(4096);
assert.notDeepEqual(image(),splash);assert.ok(ex.web_now_ms()>=1200);
const main=image();ex.web_buttons(1<<5);ex.web_enc(2,1);ex.web_render(1024);ex.web_buttons(0);ex.web_render(1024);assert.notDeepEqual(image(),main);
ex.web_midi(0x90,60,100);ex.web_render(4096);const audio=new Float32Array(ex.memory.buffer,ex.web_out_l(),4096);assert.ok(audio.some(v=>Math.abs(v)>0.0001));
ex.web_midi(0x80,60,0);ex.web_render(4096);
assert.equal(ex.web_sample_rate(),44100);
const render=()=>ex.web_render(1024);
const button=b=>{ex.web_buttons(1<<b);render();ex.web_buttons(0);render();};
const hold=b=>{ex.web_buttons(1<<b);render();for(let i=0;i<5;i++)ex.web_render(4096);ex.web_buttons(0);render();};
const combo=b=>{ex.web_buttons(1<<5);render();ex.web_buttons((1<<5)|(1<<b));render();ex.web_buttons(0);render();};
button(6); // HOME returns from sound.
assert.equal(ex.web_selected_pad(),7);
assert.equal(ex.web_held_pads(),0);
ex.web_keys((1<<7)|(1<<14));render();
for(const n of [60,64,67,71,74])assert.equal(ex.web_pitch_owned(n),1);
assert.equal(ex.web_selected_pad(),14);
ex.web_enc(3,1);render();assert.equal(ex.web_pad_octave(),4);
assert.equal(ex.web_pitch_owned(79),1);
ex.web_keys(1<<7);render();assert.equal(ex.web_pitch_owned(79),0);
assert.equal(ex.web_pitch_owned(60),1);
ex.web_keys(0);render();assert.equal(ex.web_sounding_pads(),0);
ex.web_enc(3,-1);render();assert.equal(ex.web_sounding_pads(),0); // Silent edit.
combo(3);assert.equal(ex.web_latch(),1);
ex.web_keys(1<<9);render();ex.web_keys(0);render();
assert.equal(ex.web_held_pads(),0);assert.equal(ex.web_sounding_pads(),1<<9);
ex.web_keys(1<<11);render();assert.equal(ex.web_sounding_pads(),1<<11);
ex.web_buttons((1<<12)|(1<<13));render();ex.web_buttons(0);render();
assert.equal(ex.web_sounding_pads(),0);assert.equal(ex.web_latch(),0);
ex.web_keys(0);render(); // Release the still-physical contact after panic.
combo(0);assert.equal(ex.web_view(),4); // FX, consumed combo.
// Shared device composition: page edits stay live while pad ownership remains.
ex.web_keys(1<<7);render();
const fxOwned=Array.from({length:128},(_,n)=>n).filter(n=>ex.web_pitch_owned(n));
assert.ok(fxOwned.length>=3);
ex.web_enc(0,-ex.web_fx_page());render();assert.equal(ex.web_fx_page(),0);
ex.web_enc(3,5);render();assert.equal(ex.web_fx_value(0),5);
assert.equal(ex.web_sound_modified(),1);assert.equal(ex.web_pitch_owned(fxOwned[0]),1);
ex.web_enc(2,1);render();assert.equal(ex.web_fx_page(),1); // PRESETS selects FX pages.
button(4);assert.equal(ex.web_sound_modified(),0);assert.equal(ex.web_pitch_owned(fxOwned[0]),1); // EDIT undo.
ex.web_enc(3,-1);render();assert.equal(ex.web_sound_modified(),1);
button(6);ex.web_enc(2,1);render();assert.equal(ex.web_fx_confirm(),2);
assert.equal(ex.web_pitch_owned(fxOwned[0]),1);
hold(1);assert.equal(ex.web_view(),8);assert.equal(ex.web_fx_confirm(),0);
assert.equal(ex.web_sound_modified(),1);assert.equal(ex.web_pitch_owned(fxOwned[0]),1);
button(6);
ex.web_keys(0);render();
button(6);button(5);assert.equal(ex.web_view(),5); // Options.
button(6);assert.equal(ex.web_view(),0);
// Bank browser uses the shared app/control/quiet-save code in WASM.
const settle=()=>{for(let i=0;i<100;i++)ex.web_render(4096);};
settle();const previous=ex.web_bank_fingerprint();
hold(1);assert.equal(ex.web_view(),8);assert.equal(ex.web_bank_index(),0);
const browser=image();button(10);settle();
assert.equal(ex.web_bank_pending(),0);assert.equal(ex.web_bank_can_undo(),1);
assert.equal(ex.web_bank_modified(),0);assert.notEqual(ex.web_bank_fingerprint(),previous);
const loaded=ex.web_bank_fingerprint();
assert.equal(ex.web_sound_modified(),1); // Bank recall preserves the edited sound.
button(6);ex.web_enc(3,1);render();assert.equal(ex.web_bank_modified(),1);
ex.web_enc(3,-1);render();assert.equal(ex.web_bank_modified(),0);
hold(1);ex.web_keys(1<<7);render();button(10);assert.equal(ex.web_bank_pending(),0);
assert.equal(ex.web_bank_fingerprint(),loaded); // busy-held does not load or lose undo
ex.web_keys(0);render();button(8);assert.equal(ex.web_bank_fingerprint(),previous);
assert.equal(ex.web_bank_can_undo(),0);
ex.web_enc(0,10);render();assert.equal(ex.web_bank_index(),10);
assert.notDeepEqual(image(),browser);button(6);assert.equal(ex.web_view(),0);
console.log('ChordBoy WASM banks: browse/load, held refusal, undo, content star, user entry and HOME PASS');
console.log('ChordBoy WASM: DSP, multi-pad editing/release, silent edits, latch, panic, FX/Options/HOME PASS');

// Release gate: independently encode source expectations on the host, then load
// every factory bank through actual panel events in the composed WASM app.
const expectedBanks = JSON.parse(execFileSync('python3', ['-c', `
import json,sys
sys.path.insert(0,'tools')
from gen_factory_banks import read_source,payload
print(json.dumps([{'name':b['name'],'crc':int.from_bytes(payload(b)[-4:],'little'),
                  'payload':list(payload(b))} for b in read_source()]))
`], {encoding:'utf8'}));
hold(1); // Hold SEL: reopen BANKS, preserving browser selection.
ex.web_enc(0,-ex.web_bank_index());render();
for (let i=0;i<expectedBanks.length;i++) {
  const b=expectedBanks[i];
  if(i) {ex.web_enc(0,1);render();}
  assert.equal(ex.web_bank_index(),i);
  button(10);settle();
  assert.equal(ex.web_bank_pending(),0);
  assert.equal(ex.web_bank_fingerprint()>>>0,b.crc,b.name+' loaded content');
  assert.equal(ex.web_bank_modified(),0);
  assert.ok(Buffer.from(ex.memory.buffer).includes(Buffer.from(b.payload)),b.name+' compiled payload');
  console.log('WASM factory load '+b.name+' source fingerprint PASS');
}
button(6);

// Named holds use the real input threshold and undo the immediate chord bit.
for(let b=0;b<4;b++) {
  const mods=ex.web_pad_modifiers(),latch=ex.web_latch();
  ex.web_buttons(1<<b);render();assert.equal(ex.web_pad_modifiers(),mods^(1<<b));
  for(let i=0;i<5;i++)ex.web_render(4096);
  assert.equal(ex.web_pad_modifiers(),mods);assert.equal(ex.web_view(),[4,8,3,0][b]);
  if(b===3)assert.equal(ex.web_latch(),latch^1);
  ex.web_buttons(0);render();assert.equal(ex.web_pad_modifiers(),mods);button(6);
}
if(ex.web_latch())hold(3);
combo(9);assert.equal(ex.web_view(),8);button(9);assert.equal(ex.web_view(),10);
assert.equal(ex.web_seq_armed(),0);button(11);assert.equal(ex.web_seq_armed(),1);
button(6);button(8);assert.equal(ex.web_mode(),1);button(8);assert.equal(ex.web_mode(),0);
hold(8);assert.equal(ex.web_mode(),0);assert.equal(ex.web_view(),0);
const mods=ex.web_pad_modifiers(),seen=new Set();
for(let i=0;i<16;i++) {seen.add(ex.web_pad_modifiers());ex.web_enc(1,1);render();}
assert.equal(seen.size,16);assert.equal(ex.web_pad_modifiers(),mods);
console.log('ChordBoy WASM named holds/revert, GLO+SEQ, SEQ/REC, ARP and ALGORITHM cycle PASS');
