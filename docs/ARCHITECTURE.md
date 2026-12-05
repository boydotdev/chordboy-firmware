# ChordBoy architecture and scope

This document retains the staged design/handoff history. The completed 0.5
behavior is in MANUAL.md; the final platform-diff inventory is in PROVENANCE.md.

This is the foundation contract for tasks 2443–2450. Base is Felucca 1.6.1
`a53ecf4`, engine submodule `c46e0086f69bdc26df1cd144dca9e683cc4531dd`.
All new behavior lives in `firmware/chordboy/`; no legacy application implementation
enters this tree. The foundation leaves every upstream firmware/tool executable source unchanged;
one host test preserves the alignment that its simulator otherwise strips.
Task 2444 adds the ChordBoy device/host composition. The persistence seam
remains an inert `CB_UNAVAILABLE` stub until task 2447; chord behavior is owned
by task 2443 and performance integration by task 2445. See
[CHORD-CORE.md](CHORD-CORE.md) for the implemented core and bank codec contract.

## Platform and application boundary

| Felucca subsystem | Decision and seam |
| --- | --- |
| HAL, startup, interrupts, linker map | Keep `hal/`, `crt0.S`, `app.ld`; hardware access stays in HAL. Retain watchdog, stack guards, fault handling, boot guard. |
| Loader | Keep `firmware/loader/` byte-for-byte, including loader identity and marker. No custom boot stub. |
| Update/OTA | Keep portable `src/ota.c` and wire plumbing in `usb.c`; own adapter supplies watchdog/flash/progress/commit hooks instead of the Felucca panel-dependent `ota_hw.c` presentation. |
| Flash storage | Keep `storage.c` A/B commit-last algorithm, `storage_hw.c` and `hal/fm1_flash.h`. Own tagged payloads and serializers; do not deserialize Felucca projects or legacy session structures. |
| Audio | Keep `audio.c`, DMA/ALNK HAL, fixed control-block cadence and overload shedding. No heap or unbounded ISR work. |
| Engines/presets | Keep `engines.c`, `eng_*.c`, generated tables/samples and MIT engine submodule; choose one active sound part. No VA/QUAD imports. |
| Voices/modulation | Keep `voice.c`, `params.c`, `mod.c`. One private sound part uses Felucca `track_t` as a DSP implementation detail. |
| FX/master | Keep `fx.c`, `slicer.c`, `perform.c` DSP and `master.c`; own focused controls map to Felucca parameters. No additional stereo chorus or limiter from the old app. Felucca's existing DSP/overload behavior stays. |
| USB MIDI/audio | Keep `usb.c` queues, descriptors/layout and UAC1 master capture, including 44.1/48 kHz. Input is device-to-host audio capture, not DAW audio playback into the synth. |
| TRS MIDI | Keep `midi_uart.c` and UART HAL for input. MIDI out is USB: Felucca does not provide a TRS output jack/path. |
| MIDI clock | Keep Felucca's measured tempo/pulse/transport behavior (`midi_clock.c`) behind our clock adapter. It depends on seq globals/functions; supply private compatibility hooks without running the sequencer. |
| LCD/gfx | Keep `lcd.c`, `gfx.c` and DMA strip discipline. New UI reads `cb_screen_t`; pixel font/mascot are our audited sources. |
| Installer | Keep command-line `tools/fm1_install.py` and package tools. Only branding/discovery needs small hooks if port names lose the existing `fm-1` match. No device manager or new installer website. |
| Host simulator | Keep Felucca's platform regression tests and `tests/hostsim.c` as baseline. Add a separate ChordBoy host composition; do not retrofit every old sequencer test. |
| Browser emulator | Keep Felucca `web/emu/` HAL/simulator approach, add ChordBoy source composition and UI after device/host paths work. No legacy emulator code. Browser does not emulate real USB/TRS/updates. |
| Tracks/sequencer/song/project/panel UI | Replace all musical application behavior. Do not include `seq.c`, `song_chain.c`, `project.c`, `ui*.c`, `menu_items.c`, editor/console app commands in the ChordBoy composition. Own arp/strum scheduling, banks, settings, input interpretation and UI. `panel.c` label/calibration mapping may be reused; it is hardware translation, not the old screen/menu policy. |

Felucca is a single translation unit assembled with C includes. Task 2444 adds
`firmware/chordboy/firmware.c` to compose the shared platform with adapters and
our app. Its DSP currently uses `track_t trk[4]`, `song_t` globals, an
`events_block()` callback into `seq.c`, and clock/scope/perform helpers. Retain
these **privately** while bridging the helpers. Only part 0 is playable; the
others are zero/silent, no track picker or bass part. Do not rewrite all DSP
structs or reduce `NPART` until the shared tests and target budget show it is safe.
Factory pattern data may remain in the upstream tree but is not a ChordBoy feature.

## Felucca files expected to change

The following is the bounded integration plan; the host-test alignment fix is
the only upstream source edit in this foundation.
Keep upstream defaults under guards, record each actual change here in task 2444.

| File | Required change |
| --- | --- |
| `tests/fm6bank_test.c` | Foundation: preserve the real 4-byte storage scratch alignment while removing its target-only section in the host composition. The inherited simulator strips attributes; UBSan exposed the resulting test-only misalignment. |
| `tools/build.py` | Select ChordBoy translation unit and output basename with an app selector; read `identity.h` so package and OTA match. Keep explicit upstream baseline mode. Extend MMIO checking to `firmware/chordboy/` and include its main-loop sources in size optimization. Do not derive ChordBoy identity from `--release 0.5`. |
| `tools/size_fns.py` | Include ChordBoy main-loop definitions in size marking; retain interrupt reachability protection. Audio/core/scheduler work reached by ISR must keep `-Os`. |
| `firmware/src/usb.c` | App-only configurable manufacturer/product UTF-16 descriptors, defaulting to existing Felucca values. Preserve VID/PID, layout, endpoints, packetizer, loader strings. |
| `web/emu/build.sh` | Optional ChordBoy composition/output/version selector when emulator is adapted. Keep upstream simulator build available. |
| `web/emu/felucca_web.c` | Only if shared host hooks cannot be reused through a separate `web/emu/chordboy_web.c`: guarded composition bridge, never import the old app emulator. Prefer no edit. |

No edits are planned to HAL, loader, startup, linker, `core.h`, engine, audio,
FX, voice, storage, or OTA portable sources. Their static helper dependencies
are provided by the new translation unit. If a hidden dependency makes an adapter
impractical, add a narrow guarded hook to the exact upstream file and update this
inventory; do not silently spread app policy into platform files. `README.md`
is replaced and archived verbatim, while `CREDITS.md`/`LICENSING.md` gain our line.
`BUILDING.md` remains the upstream baseline reference.

## Scope for 0.5

Keep 27 independent memories indexed by physical key 0..26 (F3..G5, MIDI 53+k).
FX/SEL/ENV/LFO toggle the four chord-quality bits on the selected pad; K1–K4
edit octave/spread/inversion/voicing. Preserve the sixteen quality combinations
and eight voicing styles using the web original as reference. BARE KEY is an
explicit option, with no key/scale quantization layers.

Keep OCT+ tap toggling ARP and OCT− tap cycling STRUM → NONE → off, with held-OCT
four-parameter panels; both OCT buttons always PANIC. A clean tap is under 250 ms;
a held panel, pad interaction or knob edit suppresses its tap. ARP defaults:
1/8, Up, 70% gate, 1 octave; rate/triplet, pattern, gate 1..200%, range 1..3.
STRUM defaults: 40 ms, Up, 0% humanize, let-ring off; interval 1..1000 ms,
Up/Down/Alternate, humanize 0..100%, let-ring toggle. NONE holds a chord silently
for SELECT wheel plucks. Schedulers are newly written, not copied.

Keep SELECT's manual strum with two-detent strings and silent gaps, bounded outer
positions, most-recent-held target/fallback, plucks ringing until release, and
suspension of that target's automatic schedule until release. Other pad owners
continue. With no pad held, SELECT controls tempo.

Keep sound choice from Felucca engines/presets, Felucca FX and sound editing,
MIDI in/out and clock, USB master audio capture, bank/settings saving, focused
Options, and the 240×240 pixel UI/Todo Boy art. Options should cover Bare Key,
Reset Key/Bank, velocity, MIDI channel/input/output/clock, tempo, motion/LEDs,
hold time, USB audio level/rate, audio output/master choices, version,
calibration and settings reset. Sound/FX details live in their own focused
panels. Avoid recreating every Felucca sequencer option. Second-core support
may remain built in but defaults off as Felucca does; it is not needed for a
single sound part until measurements justify using it.

Drop looper, bass part, key/scale layers and Key Mode, multi-view picker,
Legacy VA/QUAD, its stereo chorus/limiter, its boot stub/SAFE MODE,
device manager and web installer site. Upstream Felucca web assets remain for
merge-friendly provenance, with no ChordBoy deployment or navigation to them.
All KEEP items are feasible with the existing platform; simultaneous full
chords can exceed Felucca's eight shared voice units (FM6 has a lower cap), so
voice stealing remains. Logical/MIDI notes and ownership must remain correct
even when local polyphony is exhausted. No promise of 27 full audio chords at once.

## Stable module contracts and parallel ownership

| Module | Header/implementation | Owner |
| --- | --- | --- |
| Shared types/identity | `types.h`, `identity.h` | Foundation; coordinate changes across core/shell |
| Pure chord core | `chord_core.h`, `chord_core.c` | Task 2443 |
| Input event transport | `input.h`, `input.c` | Task 2444 |
| App/screen snapshot | `app.h`, `app.c`, `screen.h` | Task 2444, then 2445/2448 |
| Engine/MIDI adapter | `output.h`, `output.c`, own platform composition | Task 2444, integration 2445 |
| Save/load | `persistence.h`, `persistence.c` | Stub usable by 2444, implementation 2447 |
| Timing/wheel | New scheduler module behind note sink | Task 2446 |

The core owns bank, held mask, press order, selected pad and exact per-pad owned
notes. Its sink receives owner+pitch on/off, never Felucca pointers. Pad owner
is `pad+1`; USB/TRS raw-note owner ranges are separate. Same pitch from different
pads is separate ownership; the output adapter counts claims per destination
channel/pitch and emits off only for the last. A duplicate pitch within one
chord is merged. Retrigger is explicit for manual plucks. Sound switches and
PANIC flush logical claims as well as physical voices/MIDI sustain.

Transforms follow the web reference: build quality → style → spread → inversion,
clamp to MIDI 0..127 and deduplicate. Preview is pure, release uses recorded
ownership, and held edits diff notes. Incoming MIDI plays the sound as notes;
it is not implicitly remapped through the 27 physical memories or echoed back.
Clock source includes USB/TRS provenance. Bend/CC/sustain are adapter concerns.

Only the audio control boundary mutates core/scheduler/voices. Producers enqueue
bounded complete input events; overflow triggers an out-of-band panic so a lost
release cannot hang notes. Main-loop edits/storage results cross that boundary.
Use a bounded snapshot handoff (short IRQ-masked copy or versioned buffers) for
`cb_screen_t`; UI reads snapshots, not live voice pointers. Main loop performs
flash writes only when quiet and services DMA-safe strips. No file I/O in ISR.

Persistence uses explicit little-endian, tagged/versioned bank/settings payloads
inside Felucca's CRC A/B records, not raw C structs. Reserve bank A/B at
`0x97000/0x98000` (former project0) and settings A/B at `0xFC000/0xFD000`;
use a ChordBoy payload magic to reject any old project/settings record. Leave
samples/presets/FM6 bank allocations intact. Never touch `[0,0x93000)` from
persistence, OTA staging `0xE0000..0xE4FFF` or update records. Save the bank
quietly after edits; explicit SAVE also commits settings/sound/FX. Task 2447
must test interrupted writes, CRC/schema validation, migration from our own
future versions and conversion of backed-up 0.4 pad memories through documented
export bytes, without importing old structs/code. Calibration needs its own
validated platform fields in the settings encoding.

Future Felucca updates are merged from `felucca` into an isolated task branch,
with the baseline, shared DSP tests, loader tests and ChordBoy tests rerun.
Keep the exact platform-diff inventory here and all source notices intact.

## Task 2444 platform-diff inventory and handoff

The ChordBoy build defaults to `--app chordboy`; `--app felucca` keeps the
upstream composition. New app/boot/calibration/update presentation, sound,
input, output and clock adapters live only in `firmware/chordboy/`.
`boot.c` adapts Felucca main.c's startup/timer/fault paths; calibration.c adapts
its teaching loop, retaining notices. `seq_start/stop`, `motion_begin` and
`clk_pos` are private midi_clock.c compatibility hooks, never a sequencer.

Actual additional upstream source changes are limited to:

- `firmware/src/usb.c`: two guarded UTF-16 manufacturer/product descriptor
  initializer macros; absent those macros the original bytes remain.
- `tools/build.py`: app selector (ChordBoy identity/version from identity.h),
  chosen translation unit/include path, branded app copies and package, new
  directory in the MMIO audit. Loader build/identity and package gates unchanged.
- `tools/size_fns.py`: main-loop boot/display/calibration/update/persistence
  functions eligible for minsize. The ISR reachability guard remains; app/core,
  sound/output/clock callbacks explicitly stay -Os because boot-installed
  function pointers can obscure their interrupt reachability in LLVM IR.
- `web/emu/build.sh`: explicit app selector and separate ChordBoy output folder;
  original Felucca browser composition/no-argument build retained.

No edits to HAL, loader, startup assembly, linker, core.h, audio, engines, DSP,
voice, FX, storage, OTA portable core or original UI/project/sequencer sources.
Those dropped application sources are absent from the ChordBoy include graph.
New `web/emu/chordboy_web.c` shares firmware.c with a host HAL and RGB565 screen;
no change to Felucca's original hostsim.c/felucca_web.c. See CONTROLS.md for
current inert controls and the temporary calibration payload migration required
of task 2447. Do not compile the new adapter .c files individually: firmware.c
is the composition entry, as in upstream Felucca.


## Task 2445 performance handoff

See [PERFORMANCE.md](PERFORMANCE.md) for controls, physical versus latched
ownership, actual engine caps, bounded USB spool and main-loop save hook.
All integration changes stay in firmware/chordboy and its test/emulator harness.
No additional upstream platform source changes. Core adds only a styled-tone
count query; existing builders and bank schema remain compatible. The first
Felucca part FX parameter group is exposed through a focused ChordBoy page,
without including the dropped Felucca application UI. Scheduler and persistence
remain tasks 2446/2447.


## Task 2460 sound FX and user patches

[Sound FX and user patches](SOUND.md) owns the GLO-first+FX gesture and documents
the complete screen/controls/save contract. New `fx_page.c` and `patches.c` use
Felucca DSP/parameter descriptors and the portable `UP_HOST` portion of
`upreset.c`; ui.c/editor*.c remain excluded and no upstream source changed.
`cb_output_sound()` distinguishes full sound loads from transient live-FX edits
that preserve owners. Exact target values and optional source/undo metadata
round-trip through the existing 360-byte session.

| Allocation | A/B sectors | Backup object IDs | Payload |
| --- | --- | --- | --- |
| Current chord memory | 0x97000 / 0x98000 | 0 | CBKB, 147 B |
| Session | 0x99000 / 0x9A000 | 1 | CBS1, 360 B |
| User sound slots U01–U16 | 0xDC000 / 0xDD000 | 2 | Felucca UPB1, 3,080 B |
| User sound slots U17–U32 | 0xDE000 / 0xDF000 | 3 | Felucca UPB1, 3,080 B |
| User chord-memory banks (2453) | 0xA0000..0xBFFFF | 16–31 | CBUS, 176 B each |
| Calibration | 0xFC000 / 0xFD000 | device only | Existing CBC |

User-preset record layout and sector addresses are unchanged. FM6 companion
sectors, OTA staging, app and loader are untouched. The explicit current storage
map and SOUND.md supersede earlier foundation statements that save/load are stubs
or that this shell has no user presets. Task 2448 owns the joined firmware pin.

## Bank library storage reservation (task 2453)

This table is the current ChordBoy application storage map. User banks replace
part of Felucca's unused user-sample area; do not enable user-sample writers or
scanning in this composition. No bank address overlaps the user-patch/FX work.

| Region | Allocation | USB object | Felucca A/B object |
| --- | --- | --- | --- |
| 0x97000 / 0x98000 | Active CBKB v1 keys | 0 | 1 |
| 0x99000 / 0x9A000 | CBS1 v1 session (unchanged) | 1 | 2 |
| 0x9B000 / 0x9C000 | CBO1 v1 origin name/fingerprint | 4 | 3 |
| 0x9D000 / 0x9E000 | CBSQ v1 sequences, current + 16 slots (task 2488) | 5 | 4 |
| 0xC0000 / 0xC1000 | CBRT v1 MIDI routing matrix (task 2488) | 6 | 26 |
| 0xA0000..0xBFFFF | Sixteen CBUS v1 user banks; 8 KiB A/B per slot | 16–31 | 10–25 |
| 0xDC000..0xDFFFF | Felucca user-preset store (task 2460) | 2–3 | 5–6 |
| 0xFC000 / 0xFD000 | Existing CBC calibration, unchanged | not a bank object | 0 |

Other loader, update, FM6 and platform ranges remain as documented by Felucca.
Slot k uses 0xA0000+k*0x2000 (A) and A+0x1000 (B). The origin takes former
project2. `storage.c` has two guarded hooks for the application object count
and sector mapping; the A/B integrity/commit algorithm remains unchanged, and
an ordinary Felucca build compiles its original object map. `banks.h` defines
the app map, and `storage_adapter.c` translates USB IDs to Felucca object IDs.

`banks.c` owns the portable record codecs, factory data and RAM undo/origin.
`bank_browser.c` owns the app's browser/request/result handoff: only main-loop
code reads/writes flash; control-boundary code replaces keys and updates origin.
The existing app quiet/service clock guards slot writes as well as bank saves.
Factory payloads are generated from `banks/factory.json` during device builds.
See [BANKS.md](BANKS.md) for browser snapshot fields and exact record schemas.
