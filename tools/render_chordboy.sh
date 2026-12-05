#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
# Shared firmware / simulated LCD only. No MIDI backend or device flash.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/chordboy-renders design/chordboy
python3 tools/pixelart.py build --check
/usr/bin/cc -O1 -ffp-contract=off -fwrapv -w -std=gnu99 -fsanitize=undefined -fno-sanitize=shift \
    -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy tests/chordboy_draw_test.c -lm -o build/chordboy-draw-test
UBSAN_OPTIONS=halt_on_error=1 build/chordboy-draw-test build/chordboy-renders
python3 - <<'PY'
from pathlib import Path
from PIL import Image
for p in Path('build/chordboy-renders').glob('*.ppm'):
    Image.open(p).save(Path('design/chordboy')/(p.stem+'.png'))
PY
python3 tools/chordboy_sheet.py
