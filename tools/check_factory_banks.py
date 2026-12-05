#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Check/listen-proxy inputs using the REAL C codec and cb_chord_build.

The source contains controls, never guessed note lists. --check also rejects
stale generated note tables/voice-leading statistics in docs/BANKS.md.
"""
import argparse
import ctypes as ct
import subprocess
import tempfile
from pathlib import Path
from gen_factory_banks import ROOT, STYLES, QUALITIES, PITCHES, read_source, memory, payload
MARKER = '<!-- generated real-engine note tables -->'
class Memory(ct.Structure):
    _fields_ = [('quality', ct.c_uint8), ('octave', ct.c_int8), ('spread', ct.c_uint8), ('inversion', ct.c_uint8), ('voicing', ct.c_uint8)]
class Bank(ct.Structure):
    _fields_ = [('pad', Memory*27)]
class Notes(ct.Structure):
    _fields_ = [('count', ct.c_uint8), ('note', ct.c_uint8*8)]
def notes_for(lib, k, p):
    m = Memory(*memory(p)); n = Notes()
    assert lib.cb_chord_build(53+k, ct.byref(m), 0, ct.byref(n)) == 0
    return list(n.note[:n.count])
def note_name(n):
    return PITCHES[n%12]+str(n//12-1)
def report(banks, lib):
    tables=[]; summary=[]
    for b in banks:
        wire = (ct.c_uint8*147).from_buffer_copy(payload(b)); decoded = Bank()
        assert lib.cb_bank_deserialize(ct.byref(decoded), wire, 147) == 0
        assert lib.cb_bank_validate(ct.byref(decoded)) == 0
        voiced = [notes_for(lib,k,p) for k,p in enumerate(b['pads'])]
        for k,n in enumerate(voiced):
            assert n[0]>=50 and n[-1]<=86, (b['name'],k,n)
            assert all(y-x>2 or x>=55 for x,y in zip(n,n[1:])), (b['name'],k,n)
        for p in b['pads']:
            if p['voicing']=='Upper Struct': assert p['quality'] in ('7','9')
            if p['voicing']=='Quartal': assert p['quality'] in ('7','9','m7','m9','9sus4')
        if b['name']=='SO WHAT':
            assert voiced[9]==[50,55,60,65,69] and voiced[10]==[51,56,61,66,70]
            dorian={0,2,4,5,7,9,11}
            for k in (4,11,16,21,23): assert all(n%12 in dorian for n in voiced[k])
        changes = [voiced[k] for k in b['changes']]
        pairs = list(zip(changes, changes[1:]))
        leaps = [abs(a[-1]-c[-1]) for a,c in pairs]
        motion = [(sum(min(abs(x-y) for y in c) for x in a)/len(a)+sum(min(abs(y-x) for x in a) for y in c)/len(c))/2 for a,c in pairs]
        shared = [len(set(a)&set(c)) for a,c in pairs]
        summary.append(f"| {b['name']} | {min(min(n) for n in voiced)}–{max(max(n) for n in voiced)} | {len({p['voicing'] for p in b['pads']})} | {max(leaps)} | {sum(leaps)/len(leaps):.2f} | {sum(motion)/len(motion):.2f} | {sum(shared)/len(shared):.2f} |")
        tables += [f"### {b['name']} — {b['key']}", '', 'Demo changes (pad IDs, repeated phrases retained): '+', '.join(str(k) for k in b['changes'])+'.', '',
                   'Chord sequence: '+' → '.join(b['pads'][k]['root']+b['pads'][k]['quality'] for k in b['changes'])+'.', '',
                   '| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |', '| --- | --- | --- | --- | --- | --- |']
        for k,p in enumerate(b['pads']):
            tables.append(f"| {k} / {note_name(53+k)} | {p['root']}{p['quality']} | {p['voicing']} | {p['spread']} / {p['inversion']} / {p['octave']:+d} | {' '.join(note_name(n) for n in voiced[k])} | {p['role']} |")
        tables.append('')
    return '\n'.join([MARKER, '', '## Register and voice-leading report', '',
        'MIDI limits apply to **all 270 pads**, including extras. No note is below D3 (50) or above D6 (86); no adjacent 1–2-semitone interval starts below G3 (55). Values below are measured from `cb_chord_build`, not inferred from the style label. Four or more styles appear in each bank.', '',
        'Top motion is the absolute change of the highest sounding note between adjacent demo changes. Mean pitch motion is the average of the two directional mean distances to the nearest note in the next/previous chord, in semitones. It measures parsimonious pitch movement, not a promised assignment of independent legato voices. Common tones are exact MIDI matches. Repeated chords count as zero motion.', '',
        '| Bank | Full pad range (MIDI) | Styles | Largest top leap | Mean top motion | Mean pitch motion | Mean common tones |',
        '| --- | --- | --- | --- | --- | --- | --- |', *summary, '', '## Pad maps and actual notes', '',
        'Pad IDs are zero-based. Root labels are fixed physical F3..G5; octave is a relative knob offset. Flats are used for readable jazz spelling (Gb is the physical F# pad). “Chord” is the requested quality; Quartal and Upper Struct deliberately colour its literal pitch set. Read the actual notes when choosing a colour. Repeated-root pads are independent voicings.', '', *tables])
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--check', action='store_true');a=ap.parse_args()
    with tempfile.TemporaryDirectory(prefix='cb-banks-') as tmp:
        so=Path(tmp)/'core.so'
        subprocess.run(['/usr/bin/cc','-std=c99','-shared','-fPIC','-O2',str(ROOT/'firmware/chordboy/chord_core.c'),'-o',str(so)],check=True)
        text=report(read_source(),ct.CDLL(str(so)))
    doc=ROOT/'docs/BANKS.md';existing=doc.read_text();expected=existing.split(MARKER)[0]+text
    if a.check:
        if existing != expected: ap.error('note report is stale; run tools/check_factory_banks.py')
    else: doc.write_text(expected)
    print('270 real-engine pads, codec, register/low-interval limits and voice-leading report OK')
if __name__=='__main__': main()
