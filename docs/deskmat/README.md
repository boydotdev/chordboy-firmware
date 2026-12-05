# Control-plan deskmat

900 × 400 mm architectural line drawing of the FM-1 panel with every ChordBoy
control and key combo (sequencer, PATCHBOY/MATRIX routing, Bluetooth build).
Panel proportions follow `docs/controls.jpg`; text follows `docs/MANUAL.md`.
Everything is laid out on the sheet's drafting grid (5 mm minor, 10 mm module,
50 mm major): frames, device, control centres, detail cells, title block and
text baselines all sit on grid lines, and the generator asserts this (`snap()`)
and reports the count on stderr.

```sh
python3 docs/deskmat/make_deskmat.py > docs/deskmat/deskmat.svg
node docs/deskmat/render.mjs            # PDF + PNG at PX_PER_MM (default 4)
OUT=/tmp PX_PER_MM=11.811 node docs/deskmat/render.mjs   # 300 dpi PNG
THEME=dark python3 docs/deskmat/make_deskmat.py > docs/deskmat/deskmat-dark.svg
SVG=$PWD/docs/deskmat/deskmat-dark.svg NAME=chordboy-fm1-deskmat-dark node docs/deskmat/render.mjs
```

`render.mjs` uses Playwright Chromium (`PLAYWRIGHT_MODULE` overrides the path).
The PDF is the print master (fonts embedded). The SVG needs Avenir Next
Condensed and DIN Condensed (macOS system fonts). Update the generator when a
control changes.
