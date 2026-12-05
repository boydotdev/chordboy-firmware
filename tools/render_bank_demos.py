#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Render all changes through native Felucca DSP; deliver a <25 MiB joined WAV."""
import array
import json
import math
import subprocess
import sys
import wave
from pathlib import Path
from gen_factory_banks import ROOT, read_source, payload
RATE=44100

def main():
    out=ROOT/'build/bank-demos';out.mkdir(parents=True,exist_ok=True)
    exe=out/'render-banks'
    subprocess.run(['/usr/bin/cc','-O2','-ffp-contract=off','-fwrapv','-w','-std=gnu99','-Ibuild/gen','-Ifirmware/src','-Ifirmware/chordboy','tools/render_bank_demos.c','-lm','-o',str(exe)],cwd=ROOT,check=True)
    joined=out/'chordboy-ten-jazz-banks.wav';manifest=[];cursor=0
    with wave.open(str(joined),'wb') as dest:
        dest.setparams((1,2,RATE,0,'NONE','not compressed'))
        for i,b in enumerate(read_source()):
            stem=f'{i+1:02d}-'+b['name'].lower().replace(' ','-')
            pcm=out/(stem+'.pcm')
            subprocess.run([str(exe),str(pcm)],input=payload(b)+bytes(b['changes']),check=True)
            audio=pcm.read_bytes();samples=array.array('h');samples.frombytes(audio)
            if sys.byteorder!='little':samples.byteswap()
            rms=math.sqrt(sum(x*x for x in samples)/len(samples))
            peak=max(abs(x) for x in samples);clipped=sum(abs(x)>=32767 for x in samples)
            assert rms>20 and not clipped,(b['name'],peak,rms,clipped)
            with wave.open(str(out/(stem+'.wav')),'wb') as one:
                one.setparams((1,2,RATE,0,'NONE','not compressed'));one.writeframes(audio)
            dest.writeframes(audio);duration=len(samples)/RATE
            manifest.append(dict(bank=b['name'],start_seconds=round(cursor,3),duration_seconds=round(duration,3),chords=len(b['changes']),peak=peak,rms=round(rms,2),clipped_samples=clipped))
            gap=b'\0'*(RATE//2*2);dest.writeframes(gap);cursor+=duration+.5
            pcm.unlink();print(b['name'],f'{duration:.1f}s',f'peak {peak}, RMS {rms:.1f}',flush=True)
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    assert joined.stat().st_size<25*1024*1024
    print(joined,joined.stat().st_size,'bytes')
if __name__=='__main__':main()
