#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""2x nearest-neighbour review sheet of actual emulator LCD captures."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root = Path(__file__).resolve().parents[1]
out = root / 'design/chordboy'
names = [(name, caption) for name, caption in [
    ('splash','S02 / ChordBoy 0.5'), ('performance-cmaj9','Cmaj9 / live'),
    ('performance-fsharp-m7b5','F#m7b5 / Drop 2'), ('performance-a9sus4','A9sus4'),
    ('performance-fsharp-mmaj9','F#m(maj9) / Root B'), ('performance-spread','Spread 3 / actual pitches + overflow'),
    ('performance-arp','ARP'), ('performance-strum','STRUM'), ('performance-none','NONE / manual wheel'),
    ('performance-ready','Released / READY'), ('performance-bob','220 ms bob'), ('performance-blink','3.2 s blink'),
    ('arp-params','Hold OCT+ / four parameters'), ('strum-params','Hold OCT- / four parameters'),
    ('options','Options'), ('options-reset','Reset selected key confirmation'), ('credits','Felucca credits'), ('panic','Transient PANIC panel'),
    ('editor','Envelope editor'), ('patch-browser','Factory patch browser'), ('engine-browser','Engine browser'),
    ('patch-user','User patch browser'), ('patch-sends','Browser / live sends'), ('fx-0','FX / INSERT'), ('fx-1','FX / INSERT MIX'), ('fx-2','FX / SENDS'),
    ('fx-3','FX / GLOBAL CHORUS'), ('fx-4','FX / GLOBAL DELAY'), ('fx-5','FX / GLOBAL REVERB'),
    ('fx-save-pending','User patch / waiting for quiet'), ('fx-overwrite','User patch overwrite confirmation'), ('fx-discard','Discard unsaved edits'),
    ('banks-factory','Factory banks'), ('banks-user','User banks'), ('banks-empty','Empty user slot'),
    ('banks-corrupt','Corrupt user slot'), ('banks-overwrite','Bank overwrite confirmation'),
    ('banks-clear','Clear bank confirmation'), ('banks-undo','Load undone'), ('sequence','Sequence / stopped'), ('routing','MIDI routing'), ('idle','Idle / S02')]]
gap, cell, label, cols = 24, 480, 32, 4
rows = (len(names)+cols-1)//cols
sheet = Image.new('RGB',(gap+(cell+gap)*cols,gap+48+(cell+label+gap)*rows),'#0a0a0f')
d = ImageDraw.Draw(sheet)
try:
    font = ImageFont.truetype('/System/Library/Fonts/Menlo.ttc',14)
    title = ImageFont.truetype('/System/Library/Fonts/Menlo.ttc',24)
except OSError:
    font = title = ImageFont.load_default()
d.text((gap,gap-4),'CHORDBOY / FM-1 / 240 x 240 / actual strip renderer at 2x',font=title,fill='#bdf4d2')
for i,(name,caption) in enumerate(names):
    im = Image.open(out/f'{name}.png').convert('RGB')
    assert im.size == (240,240), name
    x,y = gap+i%cols*(cell+gap), gap+48+i//cols*(cell+label+gap)
    sheet.paste(im.resize((cell,cell),Image.Resampling.NEAREST),(x,y))
    d.text((x,y+cell+10),caption,font=font,fill='#a6aec7')
sheet.save(out/'sheet.png')
print(out/'sheet.png')
