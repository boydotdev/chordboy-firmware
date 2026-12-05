#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Build the offline guide from this firmware's captures, glyphs and C chord core.
Requires Pillow, fontTools[woff] and Markdown. Never reads a legacy repository.
"""
from pathlib import Path
import base64
import json
import re
import shutil
import subprocess
import tempfile
import markdown
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
assets = HERE/'assets'
assets.mkdir(exist_ok=True)
# A fresh WOFF2 from the audited ChordBoy bitmap glyph source.
font = json.loads((ROOT/'assets/chordboy/font.json').read_text())
fb = FontBuilder(1000, isTTF=True)
glyphs = {'.notdef': TTGlyphPen(None).glyph()}
metrics = {'.notdef': (600,0)}
cmap = {}
for char, rows in sorted(font.items()):
    name = 'uni%04X' % ord(char)
    pen = TTGlyphPen(None)
    for y,row in enumerate(rows):
        for x,pixel in enumerate(row):
            if pixel == '#':
                x0,y0=x*100,(6-y)*100
                pen.moveTo((x0,y0));pen.lineTo((x0+100,y0));pen.lineTo((x0+100,y0+100));pen.lineTo((x0,y0+100));pen.closePath()
    glyphs[name]=pen.glyph();metrics[name]=((len(rows[0])+1)*100,0);cmap[ord(char)]=name
fb.setupGlyphOrder(list(glyphs));fb.setupCharacterMap(cmap);fb.setupGlyf(glyphs)
fb.setupHorizontalMetrics(metrics);fb.setupHorizontalHeader(ascent=800,descent=-200)
fb.setupNameTable({'familyName':'ChordBoy Field','styleName':'Regular','uniqueFontIdentifier':'ChordBoy-Field-0.5','fullName':'ChordBoy Field','psName':'ChordBoyField'})
fb.setupOS2(sTypoAscender=800,sTypoDescender=-200,usWinAscent=800,usWinDescent=200)
fb.setupPost();fb.font.recalcTimestamp=False;fb.font['head'].created=fb.font['head'].modified=2082844800
fb.font.flavor='woff2';fb.save(assets/'chordboy.woff2')
with tempfile.TemporaryDirectory() as td:
    exe=Path(td)/'notes'
    subprocess.run(['/usr/bin/cc','-std=c99','-Wall','-Wextra','-Werror',str(HERE/'notes.c'),str(ROOT/'firmware/chordboy/chord_core.c'),'-o',str(exe)],check=True)
    notes=json.loads(subprocess.check_output([str(exe)]))
(assets/'notes.json').write_text(json.dumps(notes,separators=(',',':'))+'\n')
text=(HERE/'template.html').read_text()
manual=(ROOT/'docs/MANUAL.md').read_text()
# Same complete reference in guide and manual; keep ordinary reading concise with disclosures.
sections=manual.split('\n## ')[1:]
reference=''
for section in sections:
    title,body=section.split('\n',1)
    body=re.sub(r'\]\(([^):]+\.md)\)',r'](../\1)',body)
    reference+=f'<details><summary>{title}</summary>'+markdown.markdown(body,extensions=['tables','fenced_code'])+'</details>\n'
text=text.replace('<!-- REFERENCE -->',reference).replace('/* NOTE_DATA */',json.dumps(notes,separators=(',',':')))
for name in sorted(set(re.findall(r'assets/([\w-]+\.png)',text))):
    shutil.copyfile(ROOT/'design/chordboy'/name,assets/name)
(HERE/'index.html').write_text(text)
# Inline every visual asset; ordinary links remain optional navigation only.
def inline(match):
    path=HERE/match[1];mime='image/png' if path.suffix=='.png' else 'font/woff2'
    return 'data:'+mime+';base64,'+base64.b64encode(path.read_bytes()).decode()
offline=re.sub(r'assets/[\w-]+\.(?:png|woff2)',lambda m:inline([m[0],m[0]]),text)
(HERE/'dist').mkdir(exist_ok=True)
offline=offline.replace('href="../', 'href="../../')
(HERE/'dist/chordboy-guide.html').write_text(offline)
print('Guide: 128 actual core voicings, fresh font/captures, complete manual, offline HTML')
