# ChordBoy 0.5 provenance

Platform source comes only from **Felucca 1.6.1 (`a53ecf4`)**, with its unchanged
MIT engine submodule `c46e0086f69bdc26df1cd144dca9e683cc4531dd`. All original
SPDX/copyright notices remain; LICENSE is unchanged GPL version 3 text. New
ChordBoy application work is Copyright (C) 2026 ChordBoy contributors,
GPL-3.0-only. Component licences are in LICENSING.md.

## Independent application and permitted references

The new chord core, ownership, scheduler, banks, persistence adapters, FX/UI,
pixel renderer, backup protocol and tests were written in this repository.
No legacy application code, prose, tables, renderer, emulator, installer or
manager was imported. Requirements were read only from the permitted
`task/2436-polish:CHORDBOY.md` and `docs/guide/` in the old local repository.
Will’s original web chord builder supplies independent harmony behavior and
reference goldens. The minor/9sus modal Quartal correction is documented in
BANKS.md and covered independently of the remaining web goldens.

New does not mean without platform derivation: ChordBoy `boot.c`, `calibration.c`,
`device_hal.h`, `host_hal.h` and `update.c` adapt Felucca platform composition
and preserve the relevant notices. The host/WASM shell uses Felucca’s platform
simulation approach. `docs/FELUCCA-README.md` is an unchanged archive of the
upstream README, not ChordBoy-authored prose.

The 0.5 guide was rewritten from requirements, with a new HTML/CSS/script,
a fresh font generated from our audited bitmap glyphs and musical diagrams
compiled from `firmware/chordboy/chord_core.c`. No old guide source, font binary,
screenshot or note-data file was copied. Captures in `design/chordboy/` and
`docs/guide/assets/` are regenerated from this repository’s real firmware renderer
against controlled host fixtures. The contact sheet is a layout of those images.

## Audited ChordBoy-owned carry-over

Source pin: local `~/code/chordboy-fm1`, `task/2436-polish`,
`46023179cb1d8666aa5412c84ec3d1aeb2dbf2ce`. Comparison point for the provenance
review: `aa5875af20e3046ee161f988c5d91d3ae66d0c74`. `git ls-tree`/`cat-file`
proved each candidate absent at that point; history and per-line blame showed
all text lines introduced by subsequent ChordBoy work. Binary art was inspected
visually and by introduction/history. The complete original hashes and full
commits are in [provenance-files.json](provenance-files.json).

| File | Introduced | Post-fork history (newest first) |
| --- | --- | --- |
| `art/prompts/todo-boy-concept.txt` | `6cc253d` | `6cc253d` |
| `art/raw/reduced.txt` | `6cc253d` | `6cc253d` |
| `art/raw/reduction-preview.png` | `6cc253d` | `6cc253d` |
| `art/raw/todo-boy-concept.png` | `6cc253d` | `6cc253d` |
| `assets/chordboy/README.md` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/blink.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/bob.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/font.json` | `6cc253d` | `c9466a0`, `e52cc60`, `6cc253d` |
| `assets/chordboy/idle.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/play.txt` | `6cc253d` | `7da8fe8`, `0ced5d6`, `6cc253d` |
| `assets/chordboy/splash-logo.json` | `7da8fe8` | `7da8fe8` |
| `assets/chordboy/splash-player.txt` | `7da8fe8` | `7da8fe8` |
| `tests/chordboy_goldens.h` | `ee5032a` | `ee5032a` |
| `tests/gen_chordboy_goldens.ts` | `ee5032a` | `ee5032a` |
| `tools/chordboy_sheet.py` | `1cf520a` | `1cf520a` |
| `tools/pixelart.py` | `6cc253d` | `e52cc60`, `7da8fe8`, `6cc253d` |


The PNGs are Todo Boy concept/reduction art, not upstream screenshots. Indexed
maps, font and logo contain ChordBoy-authored pixels. `pixelart.py` validates and
packs them, now generating `firmware/chordboy/art.h`. The sheet script only
arranges PNGs and has been adapted to current captures. The golden generator
reads Will’s web chord builder/voicing transforms; its import matched a fresh
web generation byte-for-byte. Do not expand this per-file allowlist to nearby
legacy tests or implementation files. Current edited versions intentionally
need not match the original-import hashes in the audit JSON.

## Whole-tree audit, 2026-10-15

Case-insensitive name/author/identity scans and the old lowercase-prefix scan
were run over the entire working tree, including initialized engines and ignored
build outputs, excluding Git metadata. There are **no application/source/data
hits**. The only remaining two text lines are the explicit identity to recognise
and refuse in IDENTITY.md. Historical restriction wording was rewritten to name
the forbidden lineage generically while keeping the no-import rule intact.
The raw app/package were also inspected by the offline package tests; all ten
factory payloads/names match the readable source.

No platform executable file was deleted. The new composition excludes the
sequencer, song, project and old panel/editor application sources. The ELF symbol
inventory confirms retained `ENG_DRUM`, `ENG_NOISE`, `ENG_SLICE`, sample tables,
PHYS/Rings and FM6 routines, `AF_M`/`AF_S` safety fonts and `fm1_c1_main` support.
Those credits stay even when an engine is hidden or core 1 is stopped. Fukiai
icon glyph tables and DotGothic16 are absent from the ChordBoy image/guide;
their source-only upstream assets/notices remain for the baseline.

## Files changed from Felucca 1.6.1

Every modified pre-existing file is below. Unlisted base files, including HAL,
loader, startup/linker, engine/DSP, licence texts and baseline golden data, remain
unchanged. The engine submodule pointer is unchanged.

| File | Change |
| --- | --- |
| `BUILDING.md`, `README.md` | Current ChordBoy build/install/player entry points. |
| `CREDITS.md`, `LICENSING.md` | Actual 0.5 composition, ChordBoy authorship and retained platform notices. |
| `firmware/src/audio.c` | Optional observer after mixing for quiet-save safety. |
| `firmware/src/ota.c` | Optional app SysEx dispatcher for bounded backup/restore. |
| `firmware/src/storage.c` | Guarded app object count/sector mapping for bank slots; CRC/commit algorithm unchanged. |
| `firmware/src/usb.c` | Guarded manufacturer/product strings; upstream defaults unchanged. |
| `tests/fm6bank_test.c` | Preserve scratch-buffer alignment in the host simulator; keep upstream copyright. |
| `tools/build.py` | ChordBoy composition/identity, bank/art generation, MMIO scope and branded outputs. |
| `tools/fm1_install.py` | Lazy ChordBoy backup/restore path; original update flow retained. |
| `tools/size_fns.py` | App main-loop size marking while protecting ISR-reachable code. |
| `web/emu/build.sh` | Explicit app selection and separate ChordBoy output. |

`git diff --stat a53ecf4 --` applied to the modified pre-existing files:

```text
 BUILDING.md            | 212 ++++++++++++++++---------------------------------
 CREDITS.md             |  60 +++++++-------
 LICENSING.md           | 173 ++++++++++++++--------------------------
 README.md              | 144 ++++++++++++++++++---------------
 firmware/src/audio.c   |   3 +
 firmware/src/ota.c     |   3 +
 firmware/src/storage.c |  11 ++-
 firmware/src/usb.c     |   6 ++
 tests/fm6bank_test.c   |  10 ++-
 tools/build.py         |  32 ++++++--
 tools/fm1_install.py   |  35 +++++++-
 tools/size_fns.py      |   7 ++
 web/emu/build.sh       |  27 +++++--
 13 files changed, 353 insertions(+), 370 deletions(-)

```

## Added-file inventory

The complete additions relative to `a53ecf4` are listed here. They are
ChordBoy-owned except the explicitly identified Felucca-derived adapters,
upstream README archive and allowlisted imported ChordBoy assets above.
Generated art, bank headers, captures, notes and guide output are included.
`build/` is ignored and contains generated release/test artifacts, not source.
Use `git diff --stat a53ecf4` for the full source-plus-assets change summary.

```text
CLAUDE.md
art/prompts/todo-boy-concept.txt
art/raw/reduced.txt
art/raw/reduction-preview.png
art/raw/todo-boy-concept.png
assets/chordboy/README.md
assets/chordboy/blink.txt
assets/chordboy/bob.txt
assets/chordboy/font.json
assets/chordboy/idle.txt
assets/chordboy/play.txt
assets/chordboy/splash-logo.json
assets/chordboy/splash-player.txt
banks/factory.json
design/chordboy/arp-params.png
design/chordboy/banks-clear.png
design/chordboy/banks-corrupt.png
design/chordboy/banks-empty.png
design/chordboy/banks-factory.png
design/chordboy/banks-overwrite.png
design/chordboy/banks-undo.png
design/chordboy/banks-user.png
design/chordboy/credits.png
design/chordboy/editor.png
design/chordboy/engine-browser.png
design/chordboy/fx-0.png
design/chordboy/fx-1.png
design/chordboy/fx-2.png
design/chordboy/fx-3.png
design/chordboy/fx-4.png
design/chordboy/fx-5.png
design/chordboy/fx-discard.png
design/chordboy/fx-overwrite.png
design/chordboy/fx-save-pending.png
design/chordboy/idle.png
design/chordboy/options-reset.png
design/chordboy/options.png
design/chordboy/panic.png
design/chordboy/patch-browser.png
design/chordboy/patch-user.png
design/chordboy/performance-a9sus4.png
design/chordboy/performance-arp.png
design/chordboy/performance-blink.png
design/chordboy/performance-bob.png
design/chordboy/performance-cmaj9.png
design/chordboy/performance-fsharp-m7b5.png
design/chordboy/performance-fsharp-mmaj9.png
design/chordboy/performance-none.png
design/chordboy/performance-ready.png
design/chordboy/performance-spread.png
design/chordboy/performance-strum.png
design/chordboy/sheet.png
design/chordboy/splash.png
design/chordboy/strum-params.png
docs/ARCHITECTURE.md
docs/BANKS.md
docs/BUDGETS.md
docs/CHORD-CORE.md
docs/CONTROLS.md
docs/FELUCCA-README.md
docs/IDENTITY.md
docs/INSTALL.md
docs/MANUAL.md
docs/PERFORMANCE.md
docs/PERSISTENCE.md
docs/PROVENANCE.md
docs/SOUND.md
docs/guide/README.md
docs/guide/assets/arp-params.png
docs/guide/assets/banks-factory.png
docs/guide/assets/chordboy.woff2
docs/guide/assets/editor.png
docs/guide/assets/fx-2.png
docs/guide/assets/notes.json
docs/guide/assets/patch-browser.png
docs/guide/assets/performance-cmaj9.png
docs/guide/assets/performance-ready.png
docs/guide/assets/strum-params.png
docs/guide/build.py
docs/guide/dist/chordboy-guide.html
docs/guide/index.html
docs/guide/notes.c
docs/guide/requirements.txt
docs/guide/template.html
docs/provenance-files.json
docs/releases/0.5.md
firmware/chordboy/app.c
firmware/chordboy/app.h
firmware/chordboy/art.h
firmware/chordboy/backup.c
firmware/chordboy/bank_browser.c
firmware/chordboy/banks.c
firmware/chordboy/banks.h
firmware/chordboy/boot.c
firmware/chordboy/calibration.c
firmware/chordboy/chord_core.c
firmware/chordboy/chord_core.h
firmware/chordboy/clock.c
firmware/chordboy/clock.h
firmware/chordboy/device_hal.h
firmware/chordboy/display.c
firmware/chordboy/factory_banks.h
firmware/chordboy/firmware.c
firmware/chordboy/fx_page.c
firmware/chordboy/host_hal.h
firmware/chordboy/identity.h
firmware/chordboy/input.c
firmware/chordboy/input.h
firmware/chordboy/motion.c
firmware/chordboy/motion.h
firmware/chordboy/options.c
firmware/chordboy/output.c
firmware/chordboy/output.h
firmware/chordboy/patches.c
firmware/chordboy/persistence.c
firmware/chordboy/persistence.h
firmware/chordboy/platform.h
firmware/chordboy/render.c
firmware/chordboy/screen.h
firmware/chordboy/sound.c
firmware/chordboy/storage_adapter.c
firmware/chordboy/types.h
firmware/chordboy/update.c
tests/chordboy_backup_protocol_test.c
tests/chordboy_backup_test.py
tests/chordboy_bank_storage_test.c
tests/chordboy_banks_test.c
tests/chordboy_core_test.c
tests/chordboy_draw_test.c
tests/chordboy_emu_test.mjs
tests/chordboy_fx_test.c
tests/chordboy_goldens.h
tests/chordboy_identity_test.py
tests/chordboy_input_test.c
tests/chordboy_motion_test.c
tests/chordboy_output_test.c
tests/chordboy_performance_test.c
tests/chordboy_persistence_test.c
tests/chordboy_release_test.py
tests/chordboy_shell_test.c
tests/gen_chordboy_goldens.ts
tools/check_factory_banks.py
tools/chordboy_backup.py
tools/chordboy_capture.mjs
tools/chordboy_host.sh
tools/chordboy_sheet.py
tools/chordboy_tests.sh
tools/convert_chordboy04_backup.py
tools/gen_factory_banks.py
tools/host_tests.sh
tools/pixelart.py
tools/remote_build.sh
tools/render_bank_demos.c
tools/render_bank_demos.py
tools/render_chordboy.sh
web/emu/chordboy.html
web/emu/chordboy_web.c
```
