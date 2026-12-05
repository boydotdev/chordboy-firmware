# Todo Boy art sources

ChordBoy's own audited 38×63 Pocket Prodigy frames (`idle`, `blink`, `play`,
`bob`), 47×63 Lap Session splash player, 6×8 splash logotype and 5×7 pixel font.
`.` is transparent; `1`..`f` use each map's explicit fifteen-color palette.
Keep integer scaling, binary alpha and connected silhouettes.

`python3 tools/pixelart.py build` validates the maps and generates
`firmware/chordboy/art.h` for this repository. `build --check` verifies exact
reproducibility and is a device-build gate. The flash data is 4-bpp, with zero
as transparent; the renderer emits colour runs into Felucca's existing DMA
canvas without allocating a framebuffer, decode buffer or heap storage.

`tools/render_chordboy.sh` compiles the actual ChordBoy host composition, runs
the draw assertions and writes all reviewed screens to `design/chordboy/`.
`tools/chordboy_sheet.py` makes their 2x nearest-neighbour contact sheet.
No legacy application renderer/tests/emulator were carried over.

`art/raw/` and `art/prompts/` retain our earlier concept/reduction history;
those files are not current sprite sources or firmware dependencies.
Provenance and original file hashes: [PROVENANCE.md](../../docs/PROVENANCE.md).
Copyright (C) 2026 ChordBoy contributors, GPL-3.0-only.
