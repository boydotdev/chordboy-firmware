// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ChordBoy contributors
// node tools/chordboy_capture.mjs OUTPUT.png [events.json]
// Events: {type:'keys'|'buttons', mask}, {type:'enc',role,delta},
// {type:'midi',status,data1,data2}, {type:'render',frames}. No device access.
import fs from 'node:fs';
import {spawnSync} from 'node:child_process';
const [out='build/chordboy-wasm-screen.png',script]=process.argv.slice(2);
const {instance}=await WebAssembly.instantiate(fs.readFileSync('build/chordboy-emu/felucca.wasm'),{});
const ex=instance.exports;ex._initialize();ex.web_boot();
function render(frames){while(frames>0){const n=Math.min(frames,4096);ex.web_render(n);frames-=n;}}
if(script)for(const e of JSON.parse(fs.readFileSync(script,'utf8'))){
  if(e.type==='keys')ex.web_keys(e.mask);
  else if(e.type==='buttons')ex.web_buttons(e.mask);
  else if(e.type==='enc')ex.web_enc(e.role,e.delta);
  else if(e.type==='midi')ex.web_midi(e.status,e.data1||0,e.data2||0);
  else if(e.type==='render')render(e.frames);
  else throw new Error('Unknown event '+e.type);
}
else render(65536);
const fb=new Uint8Array(ex.memory.buffer,ex.web_screen(),240*240*2),rgb=Buffer.alloc(240*240*3);
for(let i=0;i<240*240;i++){const v=fb[2*i]*256+fb[2*i+1];rgb[3*i]=(v>>11)*255/31;rgb[3*i+1]=((v>>5)&63)*255/63;rgb[3*i+2]=(v&31)*255/31;}
const result=spawnSync('python3',['-c','from PIL import Image; import sys; Image.frombytes("RGB",(240,240),sys.stdin.buffer.read()).save(sys.argv[1])',out],{input:rgb,encoding:null});
if(result.status)throw new Error(result.stderr.toString());
console.log(out);
