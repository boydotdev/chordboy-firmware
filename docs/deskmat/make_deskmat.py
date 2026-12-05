#!/usr/bin/env python3
"""ChordBoy FM-1 control-plan deskmat: architectural line drawing, 900 x 400 mm SVG.
Panel proportions follow docs/controls.jpg, but every box, control centre and
baseline is snapped to the sheet's drafting grid (5 mm minor / 10 mm module /
50 mm major) so the drawing and its background agree. `snap()` asserts this.
Text follows docs/MANUAL.md of the BLE build (sequencer, PATCHBOY/MATRIX, Bluetooth)."""
import html, math, os, sys
W, H = 900, 400
G = 5            # minor grid pitch (mm); the module is 2 G = 10 mm, major lines every 50 mm
THEME = os.environ.get('THEME', 'light')
if THEME == 'dark':  # charcoal ground, warm off-white ink, ember accent
    INK = '#e8e2d2'; FAINT = '#2a3038'; PAPER = '#14171c'; MID = '#9aa4ae'; RED = '#ef8a5a'; KEYFILL = '#20252c'
else:
    INK = '#1d2a38'; FAINT = '#c9c1ae'; PAPER = '#f2eee3'; MID = '#56606b'; RED = '#a8432f'; KEYFILL = '#e3ddcf'
FONT = "'Avenir Next Condensed','Avenir Next',Helvetica,Arial,sans-serif"
HEAD = "'DIN Condensed','Avenir Next Condensed',Helvetica,sans-serif"
out = []
CHECKED = []  # coordinates verified to sit on the grid lattice
def snap(*vals):
    for v in vals:
        assert abs(v / G - round(v / G)) < 1e-6, f'{v} is not on the {G} mm grid'
        CHECKED.append(v)
def e(s): out.append(s)
def t(x, y, s, size=3.0, weight=500, anchor='start', fill=INK, family=FONT, ls=0.15, italic=False):
    e(f'<text x="{x:.2f}" y="{y:.2f}" font-family="{family}" font-size="{size}" font-weight="{weight}" '
      f'text-anchor="{anchor}" fill="{fill}" letter-spacing="{ls}"{" font-style=\"italic\"" if italic else ""}>{html.escape(s)}</text>')
def line(x1, y1, x2, y2, w=0.25, c=INK, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ''
    e(f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{c}" stroke-width="{w}"{d} stroke-linecap="round"/>')
def rect(x, y, w, h, r=0, sw=0.3, c=INK, fill='none'):
    e(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" rx="{r:.2f}" stroke="{c}" stroke-width="{sw}" fill="{fill}"/>')
def grect(x, y, w, h, r=0, sw=0.3, c=INK, fill='none'):  # rect whose four edges must sit on grid lines
    snap(x, y, x + w, y + h); rect(x, y, w, h, r, sw, c, fill)
def gline(x1, y1, x2, y2, w=0.25, c=INK):  # structural rule on a grid line
    snap(x1, y1, x2, y2); line(x1, y1, x2, y2, w, c)
def circle(cx, cy, r, sw=0.3, c=INK, fill='none'):
    e(f'<circle cx="{cx:.2f}" cy="{cy:.2f}" r="{r:.2f}" stroke="{c}" stroke-width="{sw}" fill="{fill}"/>')
def tick(x, y, s=1.4, w=0.3):  # architectural dimension tick (45 deg slash)
    line(x - s/2, y + s/2, x + s/2, y - s/2, w)
def dim_h(x1, x2, y, label, size=2.6, ext=None):
    snap(x1, x2, y)
    line(x1, y, x2, y, 0.18)
    tick(x1, y); tick(x2, y)
    if ext is not None:
        line(x1, ext, x1, y + 1.2, 0.15, MID); line(x2, ext, x2, y + 1.2, 0.15, MID)
    t((x1 + x2) / 2, y - 1.2, label, size, 600, 'middle', ls=0.3)
def tag(cx, cy, label, r=3.2):  # keynote / detail tag, centred on a grid intersection
    snap(cx, cy)
    circle(cx, cy, r, 0.3, INK, PAPER)
    t(cx, cy + 1.15, label, 3.0, 700, 'middle', family=HEAD, ls=0)

# ---------- sheet ----------
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" viewBox="0 0 {W} {H}">')
e(f'<rect width="{W}" height="{H}" fill="{PAPER}"/>')
# drafting grid inside the inner frame: 5 mm hairline, 10 mm module, 50 mm major
def gw(v): return 0.16 if v % 50 == 0 else 0.1 if v % 10 == 0 else 0.06
for gx in range(10 + G, W - 10, G): line(gx, 10, gx, H - 10, gw(gx), FAINT)
for gy in range(10 + G, H - 10, G): line(10, gy, W - 10, gy, gw(gy), FAINT)
grect(5, 5, W - 10, H - 10, 0, 0.8); grect(10, 10, W - 20, H - 20, 0, 0.25)
# margin zone coordinates (architectural sheet border): 8 columns of 110 mm, 4 rows of 95 mm
for i, gx in enumerate(range(10, W - 10, 110)):
    t(gx + 55, 8.5, str(i + 1), 2.2, 600, 'middle', MID)
    if i: line(gx, 5, gx, 10, 0.25)
for i, gy in enumerate(range(10, H - 10, 95)):
    t(7.5, gy + 48.3, 'ABCD'[i], 2.2, 600, 'middle', MID)
    if i: line(5, gy, 10, gy, 0.25)

# ---------- plan view of the FM-1 ----------
t(20, 30, 'CHORDBOY  /  FM-1', 13, 700, family=HEAD, ls=1.2)
t(20, 37.5, 'CONTROL PLAN — LAYOUT, BUTTONS AND KEY COMBOS · CHORDBOY 0.5 (BLE) FIRMWARE', 3.4, 600, ls=0.6)
gline(20, 40, 300, 40, 0.5); line(20, 41.5, 300, 41.5, 0.15)
t(20, 47.5, 'A+B = HOLD A, THEN PRESS B     TAP < 250 MS     HOLD ≥ 400 MS     KNOBS TURN — THEY ARE NOT BUTTONS', 2.7, 600, fill=MID, ls=0.35)
tag(310, 25, '1'); t(316, 26.2, 'PLAN', 3.4, 700, family=HEAD); t(316, 30.5, 'SCALE: N.T.S.', 2.3, 600, fill=MID)

# device body 480 x 270 on the module: double outline + shadow offset (section feel)
DX, DY, DW, DH = 20, 60, 480, 270
rect(DX + 1.5, DY + 1.5, DW, DH, 6, 0.15, MID)
grect(DX, DY, DW, DH, 6, 0.9, INK, PAPER)
rect(DX + 2.5, DY + 2.5, DW - 5, DH - 5, 4.5, 0.2)
dim_h(DX, DX + DW, DY - 5, 'FM-1 TOP PANEL', ext=DY - 1)

def knob(cx, cy, name, sub, below=True, r=10):
    snap(cx, cy, cx - r, cy - r)  # centre on an intersection, rim on grid lines
    circle(cx, cy, r + 1.6, 0.18, MID); circle(cx, cy, r, 0.45, INK, PAPER); circle(cx, cy, r * 0.62, 0.2)
    line(cx, cy - r * 0.95, cx, cy - r * 0.5, 0.45)
    for a in range(0, 360, 30):  # knurl marks
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        line(cx + ca * (r + 1.6), cy + sa * (r + 1.6), cx + ca * (r + 2.4), cy + sa * (r + 2.4), 0.15, MID)
    # name = ChordBoy function (main label); sub[0] = printed hardware name (tiny tag)
    lines = name.split('\n'); phys = sub[0] if sub else ''
    if below:
        ty = cy + r + 6
        for i, ln in enumerate(lines): t(cx, ty + i * 4.0, ln, 3.6, 700, 'middle', family=HEAD, ls=0.5)
        if phys: t(cx, ty + len(lines) * 4.0 - 0.6, phys, 1.9, 600, 'middle', MID, ls=0.6)
    else:
        ty = cy - r - 4.5 - (len(lines) - 1) * 4.0
        if phys: t(cx, ty - 4.2, phys, 1.9, 600, 'middle', MID, ls=0.6)
        for i, ln in enumerate(lines): t(cx, ty + i * 4.0, ln, 3.6, 700, 'middle', family=HEAD, ls=0.5)

def button(cx, cy, name, w=20, h=20, led=True, phys=''):
    # name = ChordBoy function (main label, '\n' = two lines); phys = printed hardware name (tiny tag)
    grect(cx - w/2, cy - h/2, w, h, 2.2, 0.5, INK, PAPER)
    rect(cx - w/2 + 1, cy - h/2 + 1, w - 2, h - 2, 1.6, 0.15, MID)
    if led: circle(cx + w/2 - 2.4, cy - h/2 + 2.4, 0.7, 0.2)
    lines = name.split('\n'); size = (3.5 if max(len(l) for l in lines) <= 6 else 3.1) if h >= 20 else 3.0
    if phys and h >= 20: t(cx - w/2 + 2.2, cy - h/2 + 3.4, phys, 1.8, 700, 'start', MID, ls=0.4)
    base = cy + 1.2 + (0.9 if phys and h >= 20 else 0) - (len(lines) - 1) * size * 0.55
    for i, ln in enumerate(lines): t(cx, base + i * size * 1.1, ln, size, 700, 'middle', family=HEAD, ls=0.3)
    return cx, cy, w, h

# left knob cluster: 90 x 100 box, knobs on the 50 mm majors (x 50/100, y 90/140)
grect(30, 70, 90, 100, 3, 0.25, INK)
knob(50, 90, 'VOLUME', ['MASTER'])
knob(100, 90, 'TEMPO · PLUCK', ['SELECT'])
knob(50, 140, 'SOUNDS', ['PRESETS'])
knob(100, 140, 'UNUSED', ['ALGORITHM'])
# octave buttons: 60 x 20 group box, 20 x 10 buttons centred on (60,185) and (90,185)
grect(45, 175, 60, 20, 2.5, 0.2, MID)
c1 = button(60, 185, 'STRUM', 20, 10, led=False); c2 = button(90, 185, 'ARP', 20, 10, led=False)
t(60, 173.3, 'OCT −', 1.9, 600, 'middle', MID, ls=0.6); t(90, 173.3, 'OCT +', 1.9, 600, 'middle', MID, ls=0.6)
# display 120 x 120 with a 100 x 100 schematic performance screen
grect(140, 70, 120, 120, 4, 0.6, INK, PAPER)
sx, sy, sw_ = 150, 80, 100; sx2, sy2 = sx + sw_, sy + sw_
grect(sx, sy, sw_, sw_, 1, 0.35)
for k in range(-sw_, sw_, 3):  # glass hatch, clipped manually
    x1, y1 = sx + k, sy; x2, y2 = sx + k + sw_, sy2
    if x1 < sx: y1 += sx - x1; x1 = sx
    if x2 > sx2: y2 -= x2 - sx2; x2 = sx2
    if x1 < x2: line(x1, y1, x2, y2, 0.08, FAINT)
rect(sx + 4, sy + 4, sw_ - 8, 5, 0.6, 0.18)  # header
t(sx + 6, sy + 7.8, 'CHORDBOY', 2.2, 700, family=HEAD)
t(sx + sw_ / 2, sy + 34, 'Cmaj7', 10.5, 700, 'middle', family=HEAD)
for i, lab in enumerate(['FX m', 'SEL b7', 'ENV M7', 'LFO 9']):
    rect(sx + 4 + i * 23, sy + 42, 21, 7, 0.8, 0.18); t(sx + 14.5 + i * 23, sy + 46.6, lab, 2.1, 600, 'middle')
for i, lab in enumerate(['K1 OCT', 'K2 SPRD', 'K3 INV', 'K4 VOIC']):
    t(sx + 14.5 + i * 23, sy + 60, lab, 2.1, 600, 'middle', MID)
for k in range(15):  # mini piano
    rect(sx + 4 + k * 6.15, sy + 68, 5.6, 24, 0.5, 0.15)
t(200, 195, '240 × 240 DISPLAY', 2.6, 700, 'middle', MID, ls=0.5)
# K1..K4 on the 50 mm majors above the button columns
for i, (cx, nm, sub) in enumerate([(300, 'OCTAVE', ['K1']), (350, 'SPREAD', ['K2']),
                                   (400, 'INVERSION', ['K3']), (450, 'VOICING', ['K4'])]):
    knob(cx, 90, nm, sub, below=False)
t(375, 120, 'PERFORMANCE: SHAPE OF THE SELECTED KEY · OTHER PAGES: THE FOUR LABELLED VALUES', 2.35, 600, 'middle', MID)
# button rows: 20 x 20 buttons on a 30 mm pitch, rows centred on y 150 / 180
row1 = [(300, 'MINOR', 'FX'), (330, '♭7', 'SEL'), (360, 'MAJ7', 'ENV'),
        (390, '9TH', 'LFO'), (420, 'ENVELOPE', 'EDIT'), (450, 'OPTIONS\nSHIFT', 'GLO')]
row2 = [(300, 'BACK', 'HOME'), (330, 'SAVE', 'SAVE'), (360, 'UNDO', 'ARP'),
        (390, 'BANKS', 'SEQ'), (420, 'PLAY\nSTOP', 'PLAY'), (450, 'RECORD', 'REC')]
for cx, nm, ph in row1: button(cx, 150, nm, phys=ph)
for cx, nm, ph in row2: button(cx, 180, nm, phys=ph)
# keyboard: 460 x 105 box, 16 white keys on a 28 mm pitch, 11 black keys on the half-pitch
KX, KY, KW, KH = 30, 215, 460, 105
grect(KX, KY, KW, KH, 3, 0.35)
whites = ['F3','G3','A3','B3','C4','D4','E4','F4','G4','A4','B4','C5','D5','E5','F5','G5']
PITCH = 28; WX0 = KX + KW / 2 - 7.5 * PITCH  # 50 … 470, centred in the box
for i, nm in enumerate(whites):
    cx = WX0 + i * PITCH; kw, kh = 22, 50
    rect(cx - kw/2, 265, kw, kh, kw/2.4, 0.45, INK, PAPER); snap(265, 265 + kh)
    line(cx, 269, cx, 305, 0.15, MID)
    t(cx, 312, nm, 2.7, 700, 'middle', family=HEAD, ls=0.2)
blacks = [(0,'F#3'),(1,'G#3'),(2,'A#3'),(4,'C#4'),(5,'D#4'),(7,'F#4'),(8,'G#4'),(9,'A#4'),(11,'C#5'),(12,'D#5'),(14,'F#5')]
for k, nm in blacks:
    cx = WX0 + (k + 0.5) * PITCH; kw, kh = 20, 30
    rect(cx - kw/2, 230, kw, kh, kw/2.4, 0.45, INK, KEYFILL); snap(230, 230 + kh)
    line(cx, 234, cx, 256, 0.15, MID)
    t(cx, 246, nm, 2.4, 700, 'middle', family=HEAD, ls=0.1)
dim_h(KX, KX + KW, 335, '27 KEYS · F3 – G5 · EACH KEY REMEMBERS ITS OWN CHORD', ext=DY + DH + 1)
t(KX + KW / 2, 340, 'PRESS = PLAY ITS CHORD · LAST KEY TOUCHED IS SELECTED FOR EDITING · SEVERAL KEYS = SEVERAL CHORDS AT ONCE', 2.5, 600, 'middle', MID)
# keynote tags on the plan, pointing to detail panels
tag(280, 150, '2'); tag(280, 90, '3', 2.8)
tag(35, 185, '4', 2.8); tag(480, 180, '5', 2.8)
tag(480, 150, '6', 2.8); tag(115, 185, '7', 2.8)
# PANIC callout across both OCT buttons
pcx, pcy = (c1[0] + c2[0]) / 2, 200; snap(pcy)
line(c1[0], c1[1] + c1[3] / 2, c1[0], pcy, 0.2, RED); line(c2[0], c2[1] + c2[3] / 2, c2[0], pcy, 0.2, RED)
line(c1[0], pcy, c2[0], pcy, 0.2, RED)
t(pcx, pcy + 4, 'BOTH = PANIC', 3.0, 700, 'middle', RED, family=HEAD, ls=0.5)
t(pcx, pcy + 7.4, 'HOLD 5 S = UPDATE MODE', 2.2, 600, 'middle', RED)

# ---------- detail panels: 2 x 3 cells of 180 x 100 sharing rules, title block below ----------
GX, GY, PW, PH = 520, 20, 180, 100
grect(GX, GY, 2 * PW, 3 * PH, 0, 0.7)
def panel(col, row, num, title):
    x = GX + col * PW; y = GY + row * PH
    grect(x, y, PW, PH, 0, 0.5); gline(x, y + 10, x + PW, y + 10, 0.3)
    tag(x + 5, y + 5, num, 3.0)
    t(x + 11, y + 6.6, title, 4.4, 700, family=HEAD, ls=0.8)
    return x, y
def rows(x, y, items, col2=40, size=3.25, step=G, start=15):  # baselines on the 5 mm lattice
    yy = y + start; snap(yy)
    for a, b in items:
        if a == '—':
            line(x + 5, yy - 2.5, x + PW - 5, yy - 2.5, 0.15, FAINT); continue
        if a.startswith('#'):
            t(x + 5, yy, a[1:], size + 0.25, 700, family=HEAD, ls=0.5); yy += step; continue
        t(x + 5, yy, a, size, 700, family=HEAD, ls=0.3)
        t(x + 5 + col2, yy, b, size, 500)
        yy += step
    return yy

# 2 chord colours: 16 qualities, two columns of eight pills on a 10 mm pitch
x, y = panel(0, 0, '2', 'CHORD COLOURS — FX · SEL · ENV · LFO')
t(x + 5, y + 15, 'TOGGLES COMBINE ON THE SELECTED KEY. ALL OTHERS OFF:', 2.5, 600, fill=MID)
for j, nm in enumerate(['FX', 'SEL', 'ENV', 'LFO']):
    t(x + 9.5 + j * 6.5, y + 19.4, nm, 1.9, 700, 'middle', MID)
q = [('—','MAJOR'),('FX','MINOR'),('SEL','7'),('FX SEL','m7'),('ENV','MAJ7'),('FX ENV','m(MAJ7)'),('SEL ENV','SUS4'),('FX SEL ENV','m7♭5'),
     ('LFO','ADD9'),('FX LFO','m(ADD9)'),('SEL LFO','9'),('FX SEL LFO','m9'),('ENV LFO','MAJ9'),('FX ENV LFO','m(MAJ9)'),('SEL ENV LFO','9SUS4'),('FX SEL ENV LFO','DIM7')]
for i, (a, b) in enumerate(q):
    cx = x + 5 + (i // 8) * 90; cy = y + 25 + (i % 8) * 10; snap(cy)
    rect(cx, cy - 4, 80, 8, 0.8, 0.18)
    for j, nm in enumerate(['FX', 'SEL', 'ENV', 'LFO']):
        on = nm in a.split()
        circle(cx + 4.5 + j * 6.5, cy, 2.0, 0.25, INK, INK if on else PAPER)
    t(cx + 31, cy + 1.2, b, 3.6, 700, family=HEAD, ls=0.3)
    t(cx + 77, cy + 0.8, 'NONE' if a == '—' else a, 2.2, 600, 'end', MID)

# 3 shape + voicings + sounds
x, y = panel(1, 0, '3', 'SHAPE · VOICING · SOUND')
rows(x, y, [('K1', 'OCTAVE −3 … +3'), ('K2', 'SPREAD 0–3 · raises alternate voices by octaves'),
            ('K3', 'INVERSION · steps through the voicing'), ('K4', 'VOICING ↓')], col2=12, size=3.05)
voic = ['CLOSE', 'DROP 2', 'DROP 3', 'ROOTLESS A', 'ROOTLESS B', 'SHELL', 'QUARTAL', 'UPPER STRUCT']
for i, v in enumerate(voic):
    vx = x + 5 + (i % 4) * 42.5; vy = y + 37.5 + (i // 4) * 10
    rect(vx, vy - 3.5, 40, 7.0, 3.5, 0.2); t(vx + 20, vy + 1.1, f'{i + 1}  {v}', 2.9, 700, 'middle', family=HEAD, ls=0.3)
rows(x, y, [('PRESETS', 'browse factory + user sounds (F / U)'), ('GLO+PRESETS', 'pick engine: ANALOG PHASE LOFI SAMPLE VOICE'),
            ('', 'TRIO WHEEL GRAIN PHYS FM6'), ('EDIT', 'envelope A · D · S · R on K1–K4'),
            ('GLO+FX', 'FX pages · SELECT/PRESETS = page · EDIT = undo FX'), ('', 'INSERT · INSERT MIX · SENDS · CHORUS · DELAY · REVERB'),
            ('SAVE TAP', 'keep this sound as a user patch (U01–U32)'), ('SAVE HOLD', 'keep the whole session incl. edited sound + FX')],
     col2=33, start=60, size=3.05)

# 4 arp / strum
x, y = panel(0, 1, '4', 'ARP · STRUM · MANUAL STRINGS')
rows(x, y, [('OCT+ TAP', 'ARP on / off'), ('OCT− TAP', 'STRUM → NONE (silent, pluck with SELECT) → off'),
            ('OCT+ HOLD', 'K1 RATE 1/4…1/32T · K2 PATTERN UP DOWN UP-DOWN RANDOM'),
            ('', 'AS-PLAYED REPEAT · K3 GATE 1–200% · K4 RANGE 1–3 OCT'),
            ('OCT− HOLD', 'K1 INTERVAL 1–1000 MS · K2 UP / DOWN / ALTERNATE'),
            ('', 'K3 HUMANIZE 0–100% · K4 LET RING off / on'), ('—', ''),
            ('SELECT', 'turn while holding a key = pluck its strings'),
            ('', '2 detents per string · reverse to re-pluck'),
            ('GLO+LFO', 'LATCH · released chords keep sounding'),
            ('DEFAULTS', 'ARP 1/8 UP 70% 1 OCT · STRUM 40 MS UP 0% DRY')], col2=27)

# 5 sequencer
x, y = panel(1, 1, '5', 'SEQUENCER · BANKS')
rows(x, y, [('PLAY', 'start from step 1 / stop (sends MIDI start/stop)'), ('REC TAP', 'open SEQUENCE + arm recording · again = disarm'),
            ('STEP EDIT', 'armed + stopped: SELECT = step · key = write chord'), ('', 'OCT− = rest · OCT+ = tie (hold previous chord)'),
            ('LIVE', 'armed + playing: play keys · hold a key = ties'), ('K1 · K2', 'length 1–64 steps · rate 1/4 · 1/8 · 1/16'),
            ('REC HOLD ×2', 'within 3 s: clear every step'), ('—', ''),
            ('SEQ TAP', 'BANKS: SELECT browse 10 factory + 16 user banks'), ('', 'PLAY load · ARP undo · SAVE hold store · REC ×2 clear'),
            ('', 'each bank keeps its own sequence')], col2=27)

# 6 MIDI routing + bluetooth
x, y = panel(0, 2, '6', 'MIDI OUT · ROUTING · BLUETOOTH')
rows(x, y, [('GLO TAP', 'OPTIONS · SELECT = row · K1 = change'), ('MIDI OUT', 'OFF · ON · PATCHBOY · MATRIX'),
            ('PATCHBOY', 'voice 1 (lowest) → MIDI CH, voice 2 → CH+1 … 8 voices'), ('MATRIX', 'MIDI CHANNEL row shows ROUTING · OCT+ = edit'),
            ('ROUTING', 'SELECT dest D1–D8 · K1 channel · K2 voice · K3 on/off'), ('', 'one voice → many channels · many voices → one channel'),
            ('—', ''), ('BLUETOOTH', 'OPTIONS › BLUETOOTH · K1 up = on (after 30 s)'),
            ('', 'OFF · WAIT · ON · CONNECTED · never saved on'),
            ('MAC', 'AUDIO MIDI SETUP › MIDI STUDIO › BLUETOOTH › CONNECT'),
            ('', '"ChordBoy FM-1" · K1 down = off (restarts the unit)')], col2=27)

# 7 global / safety
x, y = panel(1, 2, '7', 'GLOBAL · SAVE · SAFETY')
rows(x, y, [('HOME', 'back to the play screen, also with keys held'), ('SAVE HOLD', 'save session: sound, FX, tempo, settings, routing'),
            ('GLO+SAVE', 'hold both 1 s: revert to the saved session'), ('SELECT', 'no key held: tempo 40–240 BPM'),
            ('OPTIONS', 'BARE KEY · RESET KEY (OCT+ ×2) · VELOCITY · MIDI IN'), ('', 'MIDI CLOCK INT / USB / TRS · MOTION · ABOUT'),
            ('—', ''), ('OCT− + OCT+', 'PANIC: all notes off, chords and sequence stop'),
            ('HOLD 5 S', 'UPDATE MODE — release before the countdown ends'),
            ('POWER ON', 'holding both OCT = button calibration'),
            ('USB-C', 'MIDI out + in · audio to computer · TRS = MIDI IN only')], col2=27)

# ---------- panel diagrams (bottom strip of panels 4, 5, 6, 7, below a rule on y + 65) ----------
def strip(col, row):
    x = GX + col * PW; y = GY + row * PH
    gline(x, y + 65, x + PW, y + 65, 0.15, MID)
    return x, y
# 4: ARP UP lane + STRUM sweep
x, y = strip(0, 1)
t(x + 5, y + 70, 'ARP UP · 1/8 · GATE 70%', 2.4, 700, fill=MID, ls=0.4)
for i in range(8):
    nx_ = x + 5 + i * 10; lvl = i % 4
    rect(nx_, y + 87.5 - lvl * 3.5, 7.0, 2.5, 0.5, 0.25, INK, INK if lvl == 3 else PAPER)
    line(nx_, y + 90.5, nx_, y + 91.5, 0.15, MID)
for i, nn in enumerate('CEGBCEGB'): t(x + 8.5 + i * 10, y + 95, nn, 1.9, 700, 'middle', MID)
t(x + 100, y + 70, 'STRUM UP · 40 MS', 2.4, 700, fill=MID, ls=0.4)
for i in range(4):
    line(x + 105 + i * 10, y + 87.5 - i * 3.5, x + 105 + i * 10, y + 90, 0.25)
    circle(x + 105 + i * 10, y + 87.5 - i * 3.5, 1.1, 0.25, INK, PAPER)
line(x + 100, y + 90, x + 140, y + 90, 0.18); tick(x + 105, y + 90, 1.0); tick(x + 115, y + 90, 1.0)
t(x + 110, y + 93.5, '40 MS', 1.8, 600, 'middle', MID)
t(x + 150, y + 80, 'NONE:', 2.4, 700, fill=MID); t(x + 150, y + 84, 'silent until', 2.1, 500, fill=MID); t(x + 150, y + 87.5, 'SELECT plucks', 2.1, 500, fill=MID)
# 5: 16-step strip on a 10 mm pitch
x, y = strip(1, 1)
t(x + 5, y + 70, 'SEQUENCE · 16 STEPS · 1/16', 2.4, 700, fill=MID, ls=0.4)
pattern = ['C', 'T', 'T', 'T', 'R', 'F', 'T', 'R', 'G', 'T', 'T', 'T', 'R', 'A', 'R', 'R']
for i, v in enumerate(pattern):
    cx_ = x + 5 + i * 10; cy_ = y + 75
    rect(cx_, cy_, 9, 9, 0.8, 0.25, INK, INK if v not in 'TR' else PAPER)
    if v == 'T': line(cx_ - 1.2, cy_ + 4.5, cx_ + 10.2, cy_ + 4.5, 0.9)
    if v not in 'TR': t(cx_ + 4.5, cy_ + 6, v, 3.0, 700, 'middle', PAPER, family=HEAD)
    t(cx_ + 4.5, cy_ + 13, str(i + 1), 1.9, 600, 'middle', MID)
t(x + PW - 5, y + 70, 'FILLED = KEY · BAR = TIE · EMPTY = REST', 2.2, 600, 'end', MID, ls=0.3)
# 6: routing grid example
x, y = strip(0, 2)
t(x + 5, y + 70, 'EXAMPLE · D1 = PAD (V1–V3, CH 1) · D2 = ALL VOICES (CH 5)', 2.4, 700, fill=MID, ls=0.3)
for v in range(8): t(x + 33 + v * 7, y + 76, f'V{v+1}', 1.9, 700, 'middle', MID)
for d, (ch, mask) in enumerate([(1, 0x07), (5, 0xFF)]):
    yy_ = y + 81 + d * 7
    t(x + 5, yy_ + 1.6, f'D{d+1}', 2.4, 700, family=HEAD); t(x + 16, yy_ + 1.6, f'CH {ch}', 2.2, 600, fill=MID)
    for v in range(8):
        on = (mask >> v) & 1
        rect(x + 30 + v * 7, yy_ - 2, 6, 4.6, 0.6, 0.2, INK, INK if on else PAPER)
t(x + 95, y + 82.6, '→ OP-XY track 1: pad patch', 2.2, 600, fill=MID)
t(x + 95, y + 89.6, '→ OP-XY track 5: lead / arp', 2.2, 600, fill=MID)
# 7: timing diagram
x, y = strip(1, 2)
t(x + 5, y + 70, 'TIMING', 2.4, 700, fill=MID, ls=0.4)
ox_ = x + 30
for lab, end, yy_ in (('TAP', 250, y + 75), ('HOLD', 400, y + 80)):
    t(x + 5, yy_ + 1.3, lab, 2.3, 700, family=HEAD)
    line(ox_, yy_, ox_ + end * 0.075, yy_, 1.3 if lab == 'TAP' else 0.5)
    t(ox_ + end * 0.075 + 2, yy_ + 0.8, f'{"<" if lab=="TAP" else "≥"} {end} MS', 2.1, 600, fill=MID)
    line(ox_, yy_ - 1.6, ox_, yy_ + 1.6, 0.2)
t(x + 5, y + 91.3, 'BOTH OCT', 2.3, 700, family=HEAD, fill=RED)
for sec, lab in ((0, 'PANIC'), (2, 'WARNING'), (5, 'UPDATE MODE')):
    px_ = ox_ + 50 + sec * 15
    line(px_, y + 88, px_, y + 92, 0.3, RED); t(px_, y + 95.5, f'{sec} S · {lab}', 1.9, 700, 'middle', RED)
line(ox_ + 50, y + 90, ox_ + 50 + 75, y + 90, 0.3, RED)

# ---------- title block: 360 x 50 under the panels, cells 120 / 130 / 60 / 50 ----------
tbx, tby, tbw, tbh = GX, 330, 2 * PW, 50
grect(tbx, tby, tbw, tbh, 0, 0.7)
for dx in (120, 250, 310): gline(tbx + dx, tby, tbx + dx, tby + tbh, 0.3)
t(tbx + 5, tby + 15, 'CHORDBOY', 12, 700, family=HEAD, ls=1.5)
t(tbx + 5, tby + 22.5, 'POCKET CHORD INSTRUMENT', 3.2, 600, ls=0.8)
t(tbx + 5, tby + 27.5, 'M-VAVE FM-1 · JIELI AC791N', 2.8, 600, fill=MID)
t(tbx + 5, tby + 40, 'FELUCCA 1.6.1 PLATFORM', 2.6, 600, fill=MID)
t(tbx + 5, tby + 45, 'hugelton / Leo Kuroshita · GPL-3.0', 2.4, 500, fill=MID)
for i, (a, b) in enumerate([('PROJECT', 'CONTROL PLAN'), ('FIRMWARE', 'CHORDBOY 0.5 · BLE BUILD'),
                            ('FEATURES', 'SEQUENCER · PATCHBOY · MATRIX'), ('DRAWN', '2026-10-17 · WILL + CHORDBOY'),
                            ('SCALE', 'N.T.S. — PANEL TRACED, NOT MEASURED')]):
    t(tbx + 124, tby + 4 + i * 10, a, 2.2, 700, fill=MID, ls=0.6)
    t(tbx + 124, tby + 8.6 + i * 10, b, 3.3, 700, family=HEAD, ls=0.4)
    if i: gline(tbx + 120, tby + i * 10, tbx + 250, tby + i * 10, 0.15)
t(tbx + 254, tby + 4, 'REVISION', 2.2, 700, fill=MID, ls=0.6)
for i, r in enumerate(['A  PATCHBOY', 'B  SEQUENCER', 'C  MATRIX', 'D  BLUETOOTH']):
    t(tbx + 254, tby + 15 + i * 10, r, 3.0, 700, family=HEAD, ls=0.3)
t(tbx + 314, tby + 4, 'SHEET', 2.2, 700, fill=MID, ls=0.6)
t(tbx + 335, tby + 30, 'A-101', 13, 700, 'middle', family=HEAD, ls=0.5)
t(tbx + 335, tby + 40, '1 OF 1', 2.6, 600, 'middle', fill=MID)

# notes block under the keyboard, baselines on the 5 mm lattice
nx, ny = 20, 350
t(nx, ny, 'GENERAL NOTES', 3.4, 700, family=HEAD, ls=0.8); line(nx, ny + 2, nx + 60, ny + 2, 0.3)
notes = ['1. EVERY KEY IS A CHORD MEMORY: TOGGLES 2 + SHAPE 3 ARE SAVED PER KEY AND AUTOSAVE AFTER ~1.5 S OF QUIET.',
         '2. CHORDS FOLLOW THE GLOBAL MODE 4 (OFF · ARP · STRUM · NONE) — ALSO WHEN THE SEQUENCER 5 PLAYS THEM.',
         '3. ROUTING 6 APPLIES TO USB AND BLUETOOTH MIDI ALIKE. HOLD SAVE TO KEEP SETTINGS ACROSS RESTARTS.',
         '4. BOTH OCT BUTTONS = PANIC. KEEP HOLDING ONLY IF YOU MEAN TO ENTER UPDATE MODE.']
for i, n in enumerate(notes): t(nx, ny + 10 + i * G, n, 2.9, 600, fill=INK, ls=0.15)
e('</svg>')
sys.stdout.write('\n'.join(out))
sys.stderr.write(f'grid check: {len(CHECKED)} structural coordinates verified on the {G} mm lattice ({THEME})\n')
