# Final 0.5 release budgets · 2026-10-15

**Color Splash (task 2496):** app 359,888 B (+1,832 B: note palette, orbit and
falloff tables, 2x2-cell compositor); RAM 61,444 of 73,728 B (12,284 spare;
+64 B for the eight per-strip atmosphere keys and the palette signature); pool
unchanged at 311,224 B. All gates pass. Package 610,090 B, SHA256
`20510a2d5b0ea79886fc527207f41e1162dfdc42ed4734a5a19daedfbdc0bc84`.
Host draw test bounds the drift to one extra strip per 15 ms tick (88 DMA
strips in 3 s with mascot motion, 89 bound; zero with Motion Off).

**MIDI routing matrix (task 2488):** app 358,056 B; RAM 61,380 of 73,728 B
(12,348 spare; per-channel send counts 16×128 B and routing state); pool
unchanged. All gates pass. Package SHA256
`8f59440595455ee66c1502cc9c6e95a3486e40c4b6df999b48ab405f3d813e03`.

**Sequencer (task 2488, installed 2026-10-17):** app 356,180 B; RAM 60,260 of
73,728 B (13,468 spare; sequences, save copy, store buffer and snapshot
fields); pool unchanged at 311,224 B. All gates pass. Package SHA256
`460167b30f20f5fc50914b1cd07a88a53b24df82ede42c306f93667aae45abad`.

**PATCHBOY MIDI Out (task 2488, installed 2026-10-17):** app 351,524 B; RAM
56,580 of 73,728 B (17,148 spare; +2,640 B for per-voice send counts and the
27×128 note-on voice table); pool unchanged at 311,224 B. All gates pass.
Package 610,090 B, SHA256
`6b006db64c38fe0cd62dc13cd0fa2b4b26dc1d39a0b87147ec964847c913c0b2`.

Measured with default `tools/remote_build.sh` on the Lenovo. Full release
inputs, validation and artifacts: [releases/0.5.md](releases/0.5.md).

| Resource | Used bytes | Capacity | Spare bytes |
| --- | ---: | ---: | ---: |
| App XIP load image | 350,824 | 581,564 | 230,740 |
| RAM data + bss + alignment | 53,940 | 73,728 | 19,788 |
| Pool | 311,224 | 368,640 | 57,416 |
| RAM/core-1 code | 3,084 | 24,576 | 21,492 |
| noinit | 204 | 15,696 | 15,492 |

`.text` 347,340 B; `.data` 400 B; `.bss` 53,492 B; alignment 48 B.
Loader raw/wrapped 8,216/6,934 B. The loader remains unchanged.
`build/chordboy.fwsc`: **610,090 bytes**, SHA256
`deb8ca52502934403306ed801dc888cab55cf8773997228c093a414294edfcce`.
The release adds documentation/tests and removes two source-only font names
from About, reducing the pixel-UI app by 12 bytes. All target headroom, RAM-call, MMIO and package gates pass. Host suite,
simulated installer, all ten factory-image/WASM-load checks and DaisySP reference
comparison pass. Hardware timing, listening and stack high-water remain for task
2450. No device contact.

Clean `git archive` build **PASS**: independent Lenovo cache, no inherited
build/gen files, pinned engines included. `cmp` confirms package, app and loader
are byte-identical; details/source pin are in the release record. The optional
V15 simulated-installer cases also pass with the verified official fixture.
Earlier measurements below are development history.

# Firmware budgets and validation

Measured 2026-10-14, stock Felucca **1.6.1 a53ecf4** with engine submodule
`c46e0086f69bdc26df1cd144dca9e683cc4531dd`, all default features and CC0
samples. No ChordBoy app/stub was linked. The fresh `tools/remote_build.sh` ran
Felucca's own `build.sh`/`tools/build.py` in Docker `fm1-build` on the Lenovo
(`user@build-host`), Linux x86_64. Image ID:
`sha256:62ed12a706e879692d23fec6f033f20967adcad380fa18e059f8fc5299fd8e43`.
JieLi toolchain: `~/.jieli/jieli-linux-toolchains-20260730.1`.
Only three SDK inputs were needed; freshly fetched from official Gitee tag
AC79NN_SDK_V1.2.1_2023-12-13, all matching Felucca build.py's pinned SHA256s.
Inputs live outside Git in `~/.cache/chordboy-firmware-sdk` on both hosts.

## Flash/RAM

| Resource | Used bytes | Capacity bytes | Spare bytes | Used |
| --- | ---: | ---: | ---: | ---: |
| App image (total XIP load image) | 511,468 | 581,564 (`0x8DFBC`) | 70,096 | 87.9% |
| `.text` (code/const) | 507,916 | part of app slot | — | — |
| RAM `.data` + `.bss`, including alignment | 60,984 | 73,728 | 12,744 | 82.7% |
| `.data` | 468 | part of RAM | — | — |
| `.bss` | 60,472 | part of RAM | — | — |
| Pool | 328,896 | 368,640 | 39,744 | 89.2% |
| `.ram_text` | 2,924 | shared 24,576 RAMTEXT | — | — |
| `.c1_text` | 160 | shared RAMTEXT | — | — |
| RAMTEXT combined | 3,084 | 24,576 | 21,492 | 12.5% |
| `.noinit` | 15,568 | 15,696 | 128 | 99.2% |
| Update loader raw | 8,216 | build gate 81,920 | 73,704 | 10.0% |
| Wrapped OTA loader | 6,934 | staging area 20,480 (headers/record also need space) | — | — |
| Installable `.fwsc` | 610,090 | container, not app usage | — | — |

The app starts at XIP `0x02000120`; RAM `0x01C08000`, pool `0x01C1A000`,
NOINIT `0x01C7C000`. Stock stacks: user `0x01C74100..0x01C7A000` (24,320 B),
system `0x01C7A100..0x01C7C000` (7,936 B), each preceded by a 256-B guard.
`.bss` has alignment between `.data` and its start; the budget is the region
end, not just sum of two section lengths. `.noinit` is almost full: do not put
ChordBoy core/banks/UI there. Normal zero-initialized RAM/pool should get spare
capacity from omitting Felucca's app UI/project state later.

Felucca gates require at least **4,096 B spare RAM** and **8,192 B spare pool**,
app within its slot, word-aligned RAM loads, correct startup bytes/address,
no ROM-address references, no direct MMIO outside HAL, and no XIP calls from
flash-busy RAM code. Baseline passed: `.ram_text` 916 instructions/no calls,
`.c1_text` 50 instructions/calls only its job, MMIO only in HAL.
Keep all these gates and extend the MMIO audit to the new directory.

Default CPU2 support is linked, but the second core is off in settings. Sound
shares eight voice units; FM6 caps at six. Scheduling and output ownership must
handle voice stealing. These are static/host results, not hardware CPU-load,
stack-high-water, timing or listening measurements.

## Reproduction/evidence

```sh
git submodule update --init
./tools/remote_build.sh
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh
```

Local ignored evidence: `build/remote-build.log`, `build/felucca.elf`,
`build/felucca.dis`, `build/loader/loader.dis`, `build/host-tests.log`,
`build/host-tests-original.log`, `build/host-tests-alignment-failure.log`,
`build/fm6bank-ubsan-fixed.log`, `build/asan-startup.sample`.
Baseline SHA256:

| Artifact | SHA256 |
| --- | --- |
| felucca.bin | `658f88303ba4986612f5b4a17d32594651f90f1caba264a970d097a840eb57f2` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |
| felucca.fwsc | `c659e81b4b8f6b29ccac3e5f09e80c78970e70206dfc38638a395b4564e0c042` |

## Host-suite outcome

The Mini is macOS 27.0.1, Apple clang 17.0.0. The first unchanged invocation
with `CC=/usr/bin/cc` passed tests up to DRUM stress, then its ASan executable
hung **before main**. `sample` showed ASan shadow initialization recursively
entering dyld/malloc and waiting on its own mutex. It was terminated; this was
not a firmware assertion failure. `tools/host_tests.sh` leaves upstream tests
unchanged and on macOS 27 removes only `address` from compiler sanitizer flags,
using UBSan instead. `CHORDBOY_HOST_SANITIZERS=upstream` retains original ASan;
`undefined` selects the workaround explicitly elsewhere. ASan memory-safety
coverage is therefore incomplete on this host, even when every suite passes.

The first UBSan run completed all suites, including the browser emulator, and
exposed one host-only alignment failure in the sanitized FM6-bank case:
`tests/hostsim.c` drops every `__attribute__`, including storage.c's scratch
buffer `aligned(4)`. The actual firmware buffer is already aligned. The narrow
fix in `tests/fm6bank_test.c` preserves 4-byte alignment while omitting the
Mach-O-incompatible target pool section. It does not alter firmware sources,
flash formats, loader or baseline budget/artifact hashes. The targeted sanitized
FM6-bank case passes after this fix. The final complete rerun exited **0** with
`ALL HOST TESTS PASSED`: storage/update/installer simulation, input/MIDI/UAC,
UI/layout, DSP golden and CPU checks, dual-core comparisons, both engine-table
suites, sanitized protocol/storage/fuzz checks, web tests and Emscripten/browser
emulator all passed. The 98 DSP golden renders were unchanged, engine standalone
renders matched all 108 references, and the browser/native 88,200-frame render
was bit-for-bit identical. Only the optional DaisySP floating-point reference
comparison was skipped because that separate checkout is absent. ASan remains
replaced by UBSan on this host, as explained above.

ChordBoy's headers/stubs also passed strict C99 syntax and a separate compile/link
smoke check (`/usr/bin/cc -Wall -Wextra -Werror -pedantic`). Carried-over harmony
goldens were independently regenerated from the web original and compared byte
for byte; reviewed art passed map/palette/frame checks. These checks validate
foundation seams/assets, not a playable ChordBoy app.

## ChordBoy shell, task 2444 (2026-10-14)

Final source build: `0c4964b`, rebased on core `b581df9`. Default
`tools/remote_build.sh` on the same Lenovo/image/toolchain/SDK now selects
`firmware/chordboy/firmware.c`, reports **FM-1_938 / ChordBoy 0.5**, and writes
`build/chordboy.fwsc`. This is a development shell, not an installation release.
The real task-2443 core is linked; persistence/schedulers/pixel UI remain later tasks.

| Resource | Used bytes | Capacity bytes | Spare bytes | Used |
| --- | ---: | ---: | ---: | ---: |
| App XIP load image | 314,344 | 581,564 | 267,220 | 54.1% |
| `.text` | 310,860 | part of app slot | — | — |
| RAM `.data` + `.bss`, including alignment | 41,796 | 73,728 | 31,932 | 56.7% |
| `.data` | 400 | part of RAM | — | — |
| `.bss` | 41,348 | part of RAM | — | — |
| Pool | 301,984 | 368,640 | 66,656 | 81.9% |
| `.ram_text` | 2,924 | shared RAMTEXT | — | — |
| `.c1_text` | 160 | shared RAMTEXT | — | — |
| RAMTEXT combined | 3,084 | 24,576 | 21,492 | 12.5% |
| `.noinit` | 204 | 15,696 | 15,492 | 1.3% |
| Update loader raw | 8,216 | 81,920 build gate | 73,704 | 10.0% |
| Wrapped OTA loader | 6,934 | 20,480 staging area | — | — |
| Installable `.fwsc` | 610,090 | container | — | — |

Compared with the foundation, the app saves 197,124 B, normal RAM 19,188 B,
pool 26,912 B and `.noinit` 15,364 B. `.bss` begins at `0x01C081C0`, leaving
48 alignment bytes after `.data`; the normal-RAM figure measures the region
end, not just the section sum. ChordBoy's input queue, core, claim bitmaps,
settings and screen snapshot use normal RAM, not `.noinit`. Four private DSP
parts remain allocated for compatibility; only part 0 receives notes. No CPU2
start occurs. No hardware CPU-load, stack high-water or listening measurement
was made; the task did not contact the FM-1.

All device gates pass: flash slot/headroom/startup/alignment, no ROM-address
references, `.ram_text` 916 instructions/no calls, `.c1_text` 50 instructions/
only its job called, no XIP calls while flash-busy, and MMIO confined to HAL
(including the new ChordBoy directory in the audit). ISR and boot-installed
sink callbacks stay `-Os`; only eligible main-loop functions receive minsize.

| Final artifact | SHA256 |
| --- | --- |
| chordboy.bin | `225156a40787f1c0991153df6c23a8bcda9772448ef7d953772e351f3f1c9e18` |
| chordboy.fwsc | `ea0616a0843a59dfa55b92a1e8ea5fd1b02acce2a8f540eb28047a6dd3debbb0` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

The loader hash is byte-for-byte identical to the foundation. An explicit
`--app felucca` rebuild also reproduced all three original foundation artifact
hashes above, including the entire package. This verifies the guarded USB
branding and build selector preserve the upstream baseline.

Validation completed:

- Strict C99/UBSan input tests: <250 ms tap, exact boundary, one-shot hold,
  timestamp wrap, modifiers/combo consumption, pad interactions, signed detents,
  27 keys, latched short presses and out-of-band overflow panic.
- Output tests: overlapping pad/raw owners, distinct USB/TRS channels, no echo,
  sustain, explicit retrigger, final-owner release, input filtering and panic.
- Shared native shell tests: calibrated mapping/signs, real core pad chords,
  audible MIDI through all ten browser-selected engines, only part 0 active,
  eight arrivals across a sound fade, branded USB descriptors, measured clock
  and 500 ms clock-loss stop. Felucca fixed-point DSP runs with `-fwrapv` and
  shift sanitizer disabled, matching its intentional signed-shift arithmetic;
  other UBSan checks halt on error. Pure input/output tests retain full UBSan.
- Headless WebAssembly tests pass. Native/WASM 240×240 screen captures match
  pixel for pixel; headless Chrome loads the complete panel and renders the
  screen. Both native and scripted WASM PNG capture commands are documented in
  CONTROLS.md. The emulator intentionally has no real USB/TRS/update hardware.
- Fake-backend installer tests discover and handshake FM-1_938 through
  ChordBoy FM-1 and cached Felucca/FM-1 port names, and verify package branding.
- Complete inherited Felucca suite exits 0 / **ALL HOST TESTS PASSED**, including
  updater/loader/storage/installer simulations, descriptors/UAC/MIDI, UI stress,
  98 DSP goldens, both 108-render engine suites, target cost gates and original
  browser/native 88,200-frame equality. macOS ASan is still replaced by UBSan
  as described above; the optional separate DaisySP comparison is absent.

Reproduce baseline regression inputs first, then restore the default app build:

```sh
./tools/remote_build.sh --app felucca
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh
./tools/remote_build.sh
./tools/chordboy_tests.sh
./tools/chordboy_host.sh
node tools/chordboy_capture.mjs build/chordboy-wasm-screen.png
```

Ignored evidence in this task's firmware worktree: `build/chordboy-device-build.log`,
`build/felucca-baseline-device-build.log`, `build/chordboy-full-host-tests.log`,
`build/chordboy-tests.log`, branded ELF/disassembly/package, native/WASM screen
PNGs and `build/chordboy-browser.png`. See CONTROLS.md for deferred controls,
the focused sound-editor rationale, and task 2447's calibration-schema handoff.


## Performance integration, task 2445 (2026-10-14)

Final source build `d3b3c4b` through `tools/remote_build.sh` on the same Lenovo/image/SDK.
No upstream platform source, loader, HAL or linker changes in this task.

| Resource | Used bytes | Capacity bytes | Spare bytes | Used |
| --- | ---: | ---: | ---: | ---: |
| App XIP load image | 316,220 | 581,564 | 265,344 | 54.4% |
| `.text` | 312,736 | part of app slot | — | — |
| RAM `.data` + `.bss`, including alignment | 42,836 | 73,728 | 30,892 | 58.1% |
| `.data` | 400 | part of RAM | — | — |
| `.bss` | 42,388 | part of RAM | — | — |
| Pool | 301,984 | 368,640 | 66,656 | 81.9% |
| `.ram_text` + `.c1_text` | 3,084 | 24,576 | 21,492 | 12.5% |
| `.noinit` | 204 | 15,696 | 15,492 | 1.3% |
| Update loader raw / wrapped | 8,216 / 6,934 | unchanged | — | — |
| Installable `.fwsc` | 610,090 | container | — | — |

Delta from the shell: +1,876 B app and +1,040 B normal RAM, pool unchanged.
The 256-packet USB spool accounts for 1,024 B plus its cursors; other changes
include latch/physical state and snapshot fields. All device gates pass:
RAM/pool headroom, app slot/startup/alignment, ROM references, flash-busy RAM
calls, `.ram_text` 916 instructions/no calls, `.c1_text` 50 instructions/only its
job, and MMIO confined to HAL. The loader remains byte-for-byte identical.

| Artifact | SHA256 |
| --- | --- |
| chordboy.bin | `5cc7b1cf41033f464ccab38f52452e71c3ec76dc2912b62e2a07f74a717f2e16` |
| chordboy.fwsc | `624ccea2cc2b2b1bf4a9baceff51ea4a36a5d6755aca6ffee44df71ed57b908f` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

Validation: strict C99/UBSan input/output/performance note-stream tests, core
17,920 goldens plus exhaustive ownership/codec checks, native DSP integration
and headless WASM performance smoke all pass. Three five-note chords demand
15 logical pitches on every browsable engine: local caps are 8 normally,
6 FM6, 4 VOICE, 3 GRAIN/PHYS. Claims/MIDI stay complete through local stealing
and arbitrary releases. The USB tests pass 128-pitch bursts and panic beyond
the platform's 64-packet ring, and recover from stalled-host spool overflow.
Captures of the playing and focused FX pages were generated and inspected.
No hardware CPU/load/listening or stack high-water measurement, device contact
or flashing. The unchanged upstream Felucca composition was not rebuilt or its
full inherited suite rerun in this task; its last complete result is above.

Evidence: ignored `build/chordboy-tests.log`, `build/chordboy-core-tests.log`,
`build/remote-build.log`, `build/chordboy-performance.png`, `build/chordboy-fx.png`.
See [PERFORMANCE.md](PERFORMANCE.md) for scheduler/persistence handoffs.

Linux validation in the Lenovo's `fm1-build` container also passes **ASan+UBSan**
for pure input/output/performance/core and the shared native DSP suite. GCC 12's
default PIE sanitizer executables produced repeated `AddressSanitizer:DEADLYSIGNAL`
without a diagnostic and were stopped; non-PIE builds completed all suites.
The successful run used `-no-pie -fsanitize=address,undefined
-fno-sanitize-recover=all`, `ASAN_OPTIONS=detect_leaks=0:handle_segv=0`, and the
same DSP-only `-fwrapv -fno-sanitize=shift` conventions as the native runner.
Leak checks were disabled; no task module allocates. Reproduce, inside the
container with this repo at /work and its generated build/gen present:

```sh
cd /work
cc -no-pie -std=c99 -O1 -g -Wall -Wextra -Werror -pedantic \
  -fsanitize=address,undefined -fno-sanitize-recover=all \
  tests/chordboy_performance_test.c -o build/linux-performance-test
ASAN_OPTIONS=detect_leaks=0:handle_segv=0 build/linux-performance-test
cc -no-pie -O1 -g -ffp-contract=off -fwrapv -w -std=gnu99 \
  -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover=all \
  -Ibuild/gen -Ifirmware/src -Ifirmware/chordboy \
  tests/chordboy_shell_test.c -lm -o build/linux-shell-test
ASAN_OPTIONS=detect_leaks=0:handle_segv=0 build/linux-shell-test
```

Successful Linux evidence: `build/chordboy-linux-no-pie.log`; the first 16 KiB
of the failed default-PIE experiment is retained in
`build/chordboy-linux-sanitizers.log`. Mac native/WASM PNG capture remains
usable through the commands in CONTROLS.md.

## ARP, STRUM, NONE and manual strings, task 2446 (2026-10-14)

Final source build **5e8d3b9** via `tools/remote_build.sh` on the same Lenovo,
Docker image, JieLi toolchain and SDK as above. New portable `motion.c` owns
per-pad schedules/output behind the chord core. No Felucca/HAL/loader/linker
source changed. Normal RAM holds all schedule, gate and manual-wheel state;
no allocation, pool addition or `.noinit` growth.

| Resource | Used bytes | Capacity bytes | Spare bytes | Used |
| --- | ---: | ---: | ---: | ---: |
| App XIP load image | 319,512 | 581,564 | 262,052 | 54.9% |
| `.text` | 316,028 | part of app slot | — | — |
| RAM `.data` + `.bss`, including alignment | 47,428 | 73,728 | 26,300 | 64.3% |
| `.data` | 400 | part of RAM | — | — |
| `.bss` | 46,980 | part of RAM | — | — |
| Pool | 301,984 | 368,640 | 66,656 | 81.9% |
| `.ram_text` + `.c1_text` | 3,084 | 24,576 | 21,492 | 12.5% |
| `.noinit` | 204 | 15,696 | 15,492 | 1.3% |
| Update loader raw / wrapped | 8,216 / 6,934 | unchanged | — | — |
| Installable `.fwsc` | 610,090 | container | — | — |

Delta from task 2445: **+3,292 B app, +4,592 B normal RAM**. The RAM region
measurement includes the existing 48 B alignment gap. All device gates pass:
app slot/startup/alignment, RAM/pool headroom, no ROM references, no XIP calls
while flash-busy, `.ram_text` 916 instructions/no calls, `.c1_text` 50
instructions/only its job, and MMIO confined to HAL. No warnings from the new
motion code. Loader bytes remain identical to the foundation.

| Artifact | SHA256 |
| --- | --- |
| chordboy.bin | `7645385e7c45614f327d935393f160d5603ebdd306b9a4d334f389a5067b8313` |
| chordboy.fwsc | `9d7cffbc7a1e84a81220f51f956d41f0c1cfe7ea29fa04e394b8a0018954bdf5` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

`tools/chordboy_tests.sh` passes strict C99/UBSan input/output/performance/motion,
shared native DSP composition, installer identity/fake-backend and headless
WASM checks. `tools/host_tests.sh --core-only` passes all **17,920** web voicing
goldens and core ownership/codec checks in normal and UBSan builds. Motion tests
cover eight rates at 40/120/240 BPM (with fractional-sample carry), all six
patterns, gate overlap, range dedup/clamp, tempo phase, stopped clock, time wrap,
finite strums, Alternate restarts, 200 humanize seeds, wheel gaps/edge stops/
retriggers and owner isolation. App tests cover clean taps/holds/consumption,
NONE silence, knob bounds/defaults, Ring versus Sticky lifetimes, physical
wheel fallback, view scope, panic and fresh-press recovery. Native DSP verifies
MIDI-clock pause/resume and 500 ms loss with a scheduled arp, in addition to
existing engine-cap, USB overflow and voice-stealing checks.

No FM-1 was contacted or flashed. Hardware timing, CPU load, stack high-water
and listening remain unmeasured. Scheduling emits at control boundaries, not
within the DSP sample loop. The complete inherited Felucca composition/suite was
not rerun for these ChordBoy-only changes; its last full result is recorded
above. Reproduce with `tools/remote_build.sh`, `tools/chordboy_tests.sh` and
`tools/host_tests.sh --core-only`. Local ignored evidence: `build/final-device-build.log`,
`build/remote-build.log`, `build/chordboy-tests.log`, `build/chordboy-core-tests.log`
and the ELF/disassembly/package. See PERFORMANCE.md for overlay and persistence
handoffs, especially arp rate default index **2** and transient Ring/wheel state.

Linux **ASan+UBSan** also passes input/output/performance/motion/core and the
shared native DSP suite in the Lenovo's `fm1-build` container. This uses the
prior task's non-PIE sanitizer recipe (`-no-pie -fsanitize=address,undefined
-fno-sanitize-recover=all`, `ASAN_OPTIONS=detect_leaks=0:handle_segv=0`); DSP
retains `-fwrapv -fno-sanitize=shift` for Felucca arithmetic. No task module
allocates. Evidence: `build/chordboy-linux-sanitizers.log`. Add `motion` to the
pure-suite loop in the earlier recipe to reproduce this task's coverage.

## Persistence, Options and USB backup, task 2447 (2026-10-14)

Final source **d4ccc31**, rebased over task 2446 **b314213**. Built with
`tools/remote_build.sh` on the same Lenovo/image/toolchain/SDK. ChordBoy reuses
Felucca's unchanged verified A/B `storage.c` and flash HAL; the shared audio and
OTA sources gain optional app hooks that compile away in Felucca. A separate
`--app felucca` build reproduced the foundation app, package and loader SHA256s
exactly. No stub, loader, linker or write-area changes.

| Resource | Used bytes | Capacity bytes | Spare bytes | Used |
| --- | ---: | ---: | ---: | ---: |
| App XIP load image | 325,772 | 581,564 | 255,792 | 56.0% |
| `.text` | 322,288 | part of app slot | — | — |
| RAM `.data` + `.bss`, including alignment | 48,516 | 73,728 | 25,212 | 65.8% |
| `.data` | 400 | part of RAM | — | — |
| `.bss` | 48,068 | part of RAM | — | — |
| Pool | 301,984 | 368,640 | 66,656 | 81.9% |
| `.ram_text` + `.c1_text` | 3,084 | 24,576 | 21,492 | 12.5% |
| `.noinit` | 204 | 15,696 | 15,492 | 1.3% |
| Update loader raw / wrapped | 8,216 / 6,934 | unchanged | — | — |
| Installable `.fwsc` | 610,090 | container | — | — |

Delta from the joined motion firmware: **+6,260 B app, +1,088 B normal RAM**;
pool and `.noinit` unchanged. All device gates pass: app slot/startup/alignment,
RAM/pool headroom, no ROM references, no XIP calls while flash-busy,
`.ram_text` 916 instructions/no calls, `.c1_text` 50 instructions/only its job,
and MMIO confined to HAL. Current sound parameters/FX, settings, transfer staging
and save timing state use ordinary RAM. There is no allocation or framebuffer.

| Artifact | SHA256 |
| --- | --- |
| chordboy.bin | `68da49550ce1740c92ce4df26f8bd04f482c944ccdd8d664c585ffe1f05eb52d` |
| chordboy.fwsc | `7fd29910e243d93f678bab918c206cf5bea461c80467fb2fc451e5cbaf360d8d` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

Validation completed:

- `tools/chordboy_tests.sh`: strict host/UBSan input, output, performance,
  motion, persistence and USB/Options suites; native DSP, fake installer/backend,
  real-backup converter and headless WASM all pass. The storage harness uses
  C11 for Felucca's `_Static_assert`. The pure core's 17,920 web goldens and
  ownership/codec checks also pass through `tools/host_tests.sh`.
- Real NOR simulation cuts every programmed byte of both the 147-byte bank and
  360-byte session plus commit headers. A/B fallback, corruption, read-only
  failure, individual bad-pad recovery, fresh/foreign-record defaults and
  calibration isolation pass. Timing covers exact 1500/1000 ms boundaries,
  two-second flash gap, failed writes, playback/transfer guards, wrap, stalled
  service, future ISR edit timestamps, between-poll audio activity, net-zero
  edit batches, and edits arriving during commit. Selection never writes.
- USB tests exercise bounded/in-order chunks, schema/size/CRC rejection, busy
  commits, lease expiry, live restore, one-second GLO+SAVE, double-tap Reset Key,
  CLI archive validation before writes and no automatic commit retry. Native
  descriptor validation rejects invalid engine/parameter records. Round trips
  retain every edited unsaved sound/FX parameter and every global.
- All **six real data-only backup JSONs** in `~/fm1-backups/task-2436/` convert,
  independently checked against observed pad bytes. Synthetic cases cover signed
  octaves, full modifier masks and all voicings. The real data does **not prove
  the legacy shape-field order**; the converter reports that limitation and
  offers `--shape-order`. See PERSISTENCE.md for the exact uncertainty.
- Full inherited suite exits 0 / **ALL HOST TESTS PASSED** against the freshly
  reproduced Felucca baseline: updater/loader/storage, DSP golden/cost tests,
  UI stress/layout, engine tables, sanitizer/fuzz, web installer/editor and
  native/browser 88,200-frame equality. macOS uses the previously documented
  UBSan workaround for ASan initialization; the optional external DaisySP
  comparison and official-V15 restore fixture remain unavailable.
- Linux non-PIE **ASan+UBSan** passes input/output/performance/motion/persistence/
  USB and native DSP on the Lenovo. Same recipe as above, with C11 and the new
  `persistence`/`backup_protocol` loop entries; leak checks disabled, DSP retains
  its existing `-fwrapv -fno-sanitize=shift` arithmetic conventions. The first
  strict GCC pass diagnosed a read-buffer dataflow warning; read buffers are
  now explicitly initialized and the final strict/sanitized run passes.
- Actual shared WASM drawing captures for Bare Key, Reset Key and About were
  inspected. Pixel presentation/animation remains task 2448; this task supplies
  Options snapshot fields and honors persisted Motion.

Flash allocation is documented in [PERSISTENCE.md](PERSISTENCE.md): active bank
at `0x97000/0x98000`, session `0x99000/0x9A000`, calibration remains CBC at
`0xFC000/0xFD000`. For task 2453, **`0xA0000..0xBFFFF` can hold 16 A/B user-bank
slots**, each using the same 147-byte CBKB payload. This area was Felucca's user
samples; its writers/scanning are absent from this app, so reserve it explicitly
and do not later reintroduce overlapping user-sample storage. Backup object IDs
16–31 are proposed for those slots. Task 2460 should retain CBS1's complete
sound array; engine/preset metadata alone is insufficient for edited patches.

No FM-1 was contacted or flashed. Hardware timing, flash endurance, listening,
CPU load and stack high-water remain unmeasured. Reproduce the baseline inputs
and full suite before restoring the default app:

```sh
./tools/remote_build.sh --app felucca
AC79_SDK="$HOME/.cache/chordboy-firmware-sdk" ./tools/host_tests.sh
./tools/remote_build.sh
./tools/chordboy_tests.sh
```

Ignored evidence: `build/remote-build.log`, `build/chordboy-tests.log`,
`build/chordboy-core-tests.log`, `build/chordboy-full-host-tests.log`,
`build/chordboy-linux-sanitizers.log`, `build/chordboy-linux-shell-final.log`,
ELF/disassembly/package, `build/chordboy-options.png`, `build/chordboy-reset.png`,
`build/chordboy-about.png` and the converted latest bank JSON. No brain pin edit.

## Task 2460 — patch FX editor and user sounds

Measured 2026-10-15 on the Lenovo through `tools/remote_build.sh`, using the
same JieLi toolchain, Docker image, SDK and default device features above.
Based on joined persistence/motion main `1da626dc57ec`.

| Resource | Used bytes | Capacity bytes | Spare bytes |
| --- | ---: | ---: | ---: |
| App XIP load image | 334,188 | 581,564 | 247,376 |
| `.text` | 330,704 | part of app slot | — |
| RAM `.data` + `.bss`, including alignment | 51,868 | 73,728 | 21,860 |
| `.data` | 400 | part of RAM | — |
| `.bss` | 51,420 | part of RAM | — |
| Pool | 311,224 | 368,640 | 57,416 |
| `.ram_text` + `.c1_text` | 3,084 | 24,576 | 21,492 |
| `.noinit` | 204 | 15,696 | 15,492 |
| Update loader raw / wrapped | 8,216 / 6,934 | unchanged | — |
| Installable `.fwsc` | 610,090 | container | — |

Delta from task 2447's joined build: **+8,416 B app, +3,352 B normal RAM,
+9,240 B pool**. Pool growth is two 3,080-byte user-preset mirrors and one
3,080-byte staging bank. Normal RAM includes the larger bounded backup transfer
buffer, FX targets/origins and screen fields. All device build gates pass:
app/startup/alignment, RAM/pool headroom, no ROM references or XIP calls while
flash-busy, `.ram_text` 916 instructions/no calls, `.c1_text` 50 instructions/only
its job, and MMIO confined to HAL. No upstream firmware source changed.

| Artifact | SHA256 |
| --- | --- |
| chordboy.bin | `cee41de9bd408b4931ac5323841152ee5dedbeba57a0a3754f46c6589a705cd9` |
| chordboy.fwsc | `699c212aedd48cfcdad3c0d05ee99a6de6139ead9ffdb74482fd3cece4929f3a` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

Validation:

- `tools/chordboy_tests.sh` passes strict host/UBSan input, output, performance,
  motion, persistence and USB/Options tests; real DSP FX tests; installer and
  six Python backup tests; and headless WASM smoke. The latter exercises
  held-note FX edits, page wheels, undo and discard cancellation through panel
  events, alongside the existing performance checks.
- FX tests cover every insert type's labels/ranges, send/global ranges, bounded
  smoothing, held ownership/release, modified/undo/discard, auto-naming,
  overwrite/cancel/full-store confirmation, deferred flash and edits newer than
  a pending save, all 32 user slots, exact FX and session origin round trips,
  per-slot corruption, A/B fallback, and all **3,112** interrupted-write byte
  positions in a 3,080-byte user bank plus commit header. Both user banks pass
  the real bounded USB transfer and fake-backend CLI backup/restore paths.
- The same native FX/storage/protocol harness passes Linux **ASan+UBSan** on
  the Lenovo (`-no-pie`, leak checks disabled, the inherited DSP signed-shift
  convention retained). macOS native tests use UBSan.
- `tools/host_tests.sh --core-only` passes 17,920 web golden cases, ownership,
  transforms and bank codec in plain and sanitized modes. The inherited full
  Felucca suite was not repeated: no upstream DSP/storage source changed; its
  prior joined-build results remain above.
- The real host DSP emits `build/chordboy-fx-before-after.wav`: a one-second
  stereo chord render, first with the original patch and then with FOLD. Both halves have nonzero,
  different energy. The generated plain-text FX screenshot was inspected.

Evidence is in ignored `build/chordboy-fx-tests.log`,
`build/chordboy-fx-device-build.log`, `build/chordboy-fx-linux-sanitizers.log`,
`build/chordboy-fx-before-after.wav`, and `build/chordboy-fx.png`.
[SOUND.md](SOUND.md) documents the screen-state handoff, unchanged user-preset
format, backup IDs 2/3 and optional session source/undo metadata. Task 2453's
bank sectors and IDs 16–31 remain separate. Task 2448 owns the joined pin.
No FM-1 was contacted or flashed; hardware listening, CPU load and stack
high-water remain for final installation.

## Task 2453 — preset banks, joined with patch FX/user sounds

Measured 2026-10-15 on the Lenovo through `tools/remote_build.sh`, rebased on
FX/user-sounds main `d245fa5`. Same default features, JieLi toolchain and SDK.

| Resource | Used bytes | Capacity bytes | Spare bytes |
| --- | ---: | ---: | ---: |
| App XIP load image | 340,864 | 581,564 | 240,700 |
| `.text` | 337,380 | part of app slot | — |
| RAM `.data` + `.bss`, including alignment | 52,584 | 73,728 | 21,144 |
| `.data` | 400 | part of RAM | — |
| `.bss` | 52,136 | part of RAM | — |
| Pool | 311,224 | 368,640 | 57,416 |
| `.ram_text` + `.c1_text` | 3,084 | 24,576 | 21,492 |
| `.noinit` | 204 | 15,696 | 15,492 |
| Update loader raw / wrapped | 8,216 / 6,934 | unchanged | — |
| Installable `.fwsc` | 610,090 | container | — |

Delta from task 2460: **+6,676 B app, +716 B normal RAM, no pool growth**.
The ten const factory payloads/names occupy **1,640 B** within the app image.
RAM includes the user-name directory, previous-key/origin undo and bounded work
records; there is no heap allocation for banks. Flash storage reserves **128 KiB**
at `0xA0000..0xBFFFF` for sixteen independent 8 KiB A/B slot pairs, plus **8 KiB**
at `0x9B000..0x9CFFF` for saved origin. These reservations are separate from the
app load image and from FX/user patches at `0xDC000..0xDFFFF`. Calibration,
settings and loader allocations remain unchanged. See ARCHITECTURE.md/BANKS.md.

All device gates pass: startup/alignment/headroom, no ROM references or XIP calls
while flash-busy, `.ram_text` 916 instructions/no calls, `.c1_text` 50 instructions,
and MMIO confined to HAL. The only upstream-source change is the guarded
storage count/address extension; default Felucca retains its original map.

| Artifact | SHA256 |
| --- | --- |
| chordboy.bin | `9162eb752e85b6093d2fcd164e16c2e740062838f3693a4574bb7b39f883037e` |
| chordboy.fwsc | `28ac9f72bb4af8ff8e19d6c23138546c73faf25ee36814d3ad63c08dcc50cc10` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

Validation:

- `tools/chordboy_tests.sh`: strict host/UBSan input/output/performance/motion,
  persistence, banks, NOR, USB, native DSP shell and FX; seven Python backup tests,
  installer identity; and shared-composition WASM smoke. Browser checks include
  opening during held notes, cancelling unrelated FX confirmation, preserving
  edited sound, load/undo, busy refusal, origin/content star and HOME.
- All ten generated banks match the readable source and validate through the C
  codec. All **270 pads** satisfy D3..D6 register and low-interval limits. The
  generated report lists actual notes and tune-order motion; largest top-voice
  leaps are **1–5 semitones**. Each bank uses six to eight voicing styles.
- `tools/host_tests.sh --core-only`: plain and UBSan core checks pass, including
  **16,800** unchanged web golden cases and **20,480** independent corrected
  minor/sus Quartal transformation cases. BANKS.md explains the intentional
  rooted So What/9sus correction and its effect on saved Quartal memories.
- Slot NOR tests cover **3,328** interrupted-write byte positions over all sixteen
  A/B pairs, per-slot inner/outer corruption, fallback, tombstones and protected
  regions. The original Felucca storage harness also passes with UBSan.
- Linux **ASan+UBSan** also passes input, bank/library, all slot power cuts, USB
  and the joined native FX/storage/protocol harness on the Lenovo (`-no-pie`,
  leak checks disabled; inherited DSP signed-shift convention retained).
- USB covers all sixteen slots, current RAM keys, origin ID **4**, explicit empty
  tombstones, nested validation, consecutive restores, held refusal and patch
  IDs **2/3**. Six real legacy backup files convert; the attached latest 0.4.3
  archive independently validates objects **0/4/16**, including MY 0.4 KEYS.
- Real host DSP renders ten default SOFT PAD demos at 90 BPM/two beats per chord;
  the joined native 44.1 kHz mono WAV is **23,784,644 B**, with nonzero signal and
  zero clipped samples in every bank. Audio, timing manifest, complete note
  tables and the migration archive are attached to task 2453.

Evidence: `build/chordboy-banks-joined-tests.log`,
`build/chordboy-banks-core.log`, `build/chordboy-banks-joined-device.log`,
`build/chordboy-banks-linux-sanitizers.log`, `build/felucca-storage-banks-test.log`,
`build/bank-demo-render.log`, `build/bank-demos/`, `build/bank-browser.png`,
`build/bank-header.png` and the ELF/package. Hardware listening, CPU load and
stack high-water remain for installation. No FM-1 was contacted or flashed.
Task 2448 owns the joined brain pin; highlighted-bank audition is omitted to
preserve established note ownership. The bank browser screen-state seam and
USB/storage formats are in BANKS.md.

## Pixel UI, task 2448 (2026-10-15)

Measured on the Lenovo with `tools/remote_build.sh`, on joined bank/FX main
`e3f6f44`. Same toolchain, SDK, default features and identity **FM-1_938 /
ChordBoy 0.5**. No HAL, linker, storage map, loader or engine changes.

| Resource | Used bytes | Capacity bytes | Spare bytes |
| --- | ---: | ---: | ---: |
| App XIP load image | 350,836 | 581,564 | 230,728 |
| `.text` | 347,352 | part of app slot | — |
| RAM `.data` + `.bss`, including alignment | 53,940 | 73,728 | 19,788 |
| `.data` | 400 | part of RAM | — |
| `.bss` | 53,492 | part of RAM | — |
| Pool | 311,224 | 368,640 | 57,416 |
| `.ram_text` + `.c1_text` | 3,084 | 24,576 | 21,492 |
| `.noinit` | 204 | 15,696 | 15,492 |
| Update loader raw / wrapped | 8,216 / 6,934 | unchanged | — |
| Installable `.fwsc` | 610,090 | container | — |

Delta from the joined task-2453 build: **+9,972 B app, +1,356 B normal RAM,
no pool growth**. App use is 60.3%, normal RAM 73.2%, pool 84.4%. The immutable
mascot frames occupy 4,788 B (four 38×63 4-bpp maps); the splash sprite is 1,481 B.
There is no new raster/decode buffer or heap allocation. The renderer reuses
Felucca's existing canvas, composing 240×32 strips (the last is 16 rows).
Its cache is an 864-byte screen snapshot and two 32-bit fingerprints per strip.
Sprite nibbles become horizontal colour runs directly in that RAM canvas.
`cv_begin` synchronizes DMA before canvas reuse. Only RAM pixels reach LCD DMA.

Identical state/animation ticks do no composition or DMA; revision-only changes
are ignored. Other state changes compare rendered strip fingerprints to avoid
sending unaffected strips. Animation-only changes compose only the source
frames' differing rows: active 220 ms bob touches **three strips / 46,080 B**,
and the brief 3.2 s blink touches **one strip / 15,360 B**. These are this
renderer’s 32-row, full-width strips, rather than the old renderer's strip sizes.
Motion Off retains its frame with zero animation DMA. Safety-screen paths
invalidate the cache after drawing outside the application compositor.

All device gates pass: startup/alignment/headroom, app slot, no ROM references,
no XIP calls while flash-busy, `.ram_text` 916 instructions/no calls,
`.c1_text` 50 instructions/only its job called, and MMIO confined to HAL.
The loader hash remains byte-identical to the foundation.

| Artifact | SHA256 |
| --- | --- |
| chordboy.bin | `1db4fde9416af473b3e72576254636663cc9b6e6d74d69b31ee582e0682c7e35` |
| chordboy.fwsc | `b591352f42b3c0eb94c4dea93d83929195578384ab5b63d0a5ade3565a13e7ad` |
| loader/ota.bin | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

Validation:

- `tools/pixelart.py build --check` validates the audited art and exact generated
  header; it is now also a device build gate.
- `tools/render_chordboy.sh` exercises the actual composed firmware/LCD HAL:
  **1,536 root × quality × voicing layouts**, 512 pitch-extreme/spread cases,
  every piano key's rendered membership, released preview, overflow arrow,
  sprite-only pixel/strip locality, unchanged DMA, Motion Off, 1.2 s splash,
  input skip, idle wake and 300 mixed-page/confirmation transitions.
  Incremental output equals a fresh full render in every layout/transition.
- The draw harness passes **Linux ASan + UBSan** on the Lenovo (`-no-pie`, leak
  checks disabled; inherited DSP shift convention retained). The Mini uses
  UBSan, as explained in the foundation section above.
- `tools/chordboy_tests.sh` passes the joined input/output/performance/motion,
  persistence, bank/NOR/USB, native DSP, FX/user patch and backup tests, plus
  WASM controls. Added checks verify corrupt bank snapshot state and envelope
  edits that preserve owners, return to clean, save/reload through user patches,
  and match the real five-row factory/user/engine browser selection.
- `tools/host_tests.sh --core-only` passes both core runs: 16,800 web goldens
  and 20,480 corrected modal Quartal cases each. Native and WASM default screen
  captures compare pixel-for-pixel after the splash.
- `design/chordboy/` contains actual 240×240 host-rendered screens and a 2×
  nearest-neighbour contact sheet, visually reviewed. Coverage includes all
  six FX pages, user patch save/discard/overwrite, factory/user/empty/corrupt
  banks and store/clear/undo feedback, editor, Options/credits, PANIC and idle.

Evidence: `build/pixel-device-build.log`, `build/chordboy-tests.log`,
`build/draw-tests.log`, `build/draw-linux-sanitizers.log`, `build/core-tests.log`,
`build/pixel-native.png`, `build/pixel-wasm.png`, final ELF/package and committed
review PNGs. Physical LCD readability, timing/CPU load, stack high-water and
listening remain installation checks. No FM-1 was contacted or flashed.
