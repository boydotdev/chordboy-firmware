# FM-1 device log

## Task 2450 — 2026-10-14 PDT / 2026-10-15 UTC

Installed the audited ChordBoy 0.5 release from source commit
`9530528b766ef660ca7ddb1b46fd6e2140b8a361` on Will's FM-1.
Installation and key restore completed. Will confirmed the display, banks and
keys work, but reported repeated PANIC on 2026-10-15. The cause is reproduced
offline. Will approved the tested repair and it is now installed. All saved
objects are preserved. Will confirmed the final held-pad check passed in message
19324 on 2026-10-15; installation acceptance is complete. The installed repair
source is `311b5e0af95f5dcffb440411a17e7e470a56d8e1`.

### Approval and preflight

Will approved the charged-unit/direct-USB/no-hub transition in task message
19213, answering question 19208. The old installer was exported in isolation
from `task/2436-polish:tools/fm1_install.py` to
`<scratch>/task-2450/legacy-tools/tools/fm1_install.py`.
It was used only as the legacy device utility, never imported into this repo.
The task venv is `<scratch>/task-2450/venv`, with `mido`
and `python-rtmidi`.

One preflight `--info` reported `FM-1_937 [running]`, `ChordBoy 0.4.3`.
Both package hashes matched before installation, and all 114 release-bundle
checksums passed:

- Official V15: `<scratch>/task-2432/stock/FM-1.fwsc`,
  SHA256 `db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a`.
- ChordBoy 0.5: `./build/chordboy.fwsc`,
  610,090 bytes, SHA256 `deb8ca52502934403306ed801dc888cab55cf8773997228c093a414294edfcce`.

### Backups, installation and restoration

All backup/evidence paths below are in `~/fm1-backups/task-2450/`.

1. Legacy standalone backup `fm1-backup-20261014.json` completed. Every object's
   size and CRC passed, including object 23 (144-byte legacy key bank).
   SHA256 `4dee8ac0829c9de000e45ed7516ab05f8630032081e8613bb37cda4f0531094d`.
2. Legacy installer ran the official V15 package with
   `--backup ~/fm1-backups/task-2450/v15-preinstall.json --yes`, under
   `/usr/bin/caffeinate -dims`. This second backup has identical object contents;
   all CRCs pass. SHA256
   `1d744f68b50450541ceeab65e66f7987bfeddfe6b9c5d3184bb634d65da8169a`.
   Installer exit 0, return identity `FM-1_015`. A separate new-installer `--info`
   confirmed `FM-1_015 [running]`, port `FM-1`.
3. New installer from this task worktree ran the verified 0.5 package with
   `--yes`, under `caffeinate -dims`. Exit 0, return identity `FM-1_938`.
   A separate new-installer `--info` confirmed `FM-1_938 [running]`.
   The CLI prints numeric identity only, not a display-version string.
   macOS retained the old MIDI port label; its audio device is correctly named
   `ChordBoy FM-1`, manufacturer `ChordBoy`. The handshake, not the cached
   MIDI label, identifies the running firmware.
4. `tools/convert_chordboy04_backup.py` converted the fresh standalone backup to
   `converted-0.4.3-keys.json`. The two preinstall backups contain identical keys.
   The converter's default shape order is `octave,spread,inversion,voicing`;
   its documented legacy-field-order uncertainty remains and needs comparison
   with Will's recalled recipes. No old sound/session/flash/stub data was restored.
5. New installer `--restore .../converted-0.4.3-keys.json --yes` committed
   successfully under `caffeinate`. New installer then saved
   `chordboy-0.5-after-restore.json`.
6. Parsed post-restore records passed schema/CRC validation. Objects 0 (147-byte
   current keys), 4 (36-byte origin), and 16 (176-byte user slot) match the
   conversion byte for byte. USER 01 is `MY 0.4 KEYS`; its embedded bank is
   identical to all 27 current keys.

All device commands ran serially; no `--force`, repeated probe loop, manual
sector erase, or raw legacy restore was used. Both install commands finished
before the next device operation.

### Initial acceptance evidence and PANIC investigation

macOS enumerates a stereo USB audio input `ChordBoy FM-1`, 48 kHz. A four-second
Cmaj7 (60/64/67/71, velocity 100) sent to MIDI channel 1 produced nonzero USB
capture, peak 3426/32768, without clipping. Every injected note was released.
Evidence: `usb-audio-midi-chord.wav`, `usb-audio-midi-input-test.log`.
FFmpeg's nine-second timestamp span contains only 2.472 seconds of samples;
this capture proves signal but does not establish continuous audio timing.
A subsequent PortAudio/sounddevice capture passed: 483,840 stereo frames at
48 kHz (10.080 seconds) in 10.082 seconds elapsed, no stream status flags,
peak 3722/32768, RMS 440.03. Two seconds of silence precede the held chord;
the release decays to silence. Evidence: `counted-midi-chord.wav` and
`counted-midi-chord.json`. The earlier short capture is a limitation of that
FFmpeg capture path, not reproduced with sample-counted input.

On 2026-10-15 at 15:59 UTC, Will answered the display-version, ten-factory-bank,
MY 0.4 KEYS and recalled-key checks: “that does all work, it keeps flashing
[PANIC]” (task message 19294). This confirms the requested visual checks but
raised a runtime issue. Device writes were paused until the diagnosis and
separate repair approval recorded below.

A passive 55-second physical-pad capture immediately after that reply recorded
2,642,432 stereo frames at 48 kHz with no stream flags, but zero audio and no
MIDI note events. It is inconclusive: no pad activity was observed in that
window. Evidence: `physical-pad.wav` and `physical-pad.json`. Physical-pad MIDI
output and audio were subsequently verified in the second capture below.

Read-only source inspection identified visible PANIC event paths: both OCT
buttons, app input-queue overflow, and an updater handshake. No updater process
was running during the passive capture. A separate 20.045-second passive MIDI
listen recorded 1,243 clocks and exactly one CC64/123/120 zero-value triplet on
channel 1, 0.146 seconds after opening the input; no later panic triplet or
note events occurred. This does not reproduce repeated panic, nor prove its
cause (the early messages may be pending output). Evidence:
`panic-idle-midi.json`. Will was asked whether the popup recurred hands-off
and whether it cut off held notes; his answer and the repair follow below.

### Build and rescue facts

The initially flashed package was unchanged from task 2449's clean-archive
reproducible release; no rebuild was needed for that installation. Release host/simulated
installer/Linux sanitizer/emulator checks passed upstream of this task.
App 350,824/581,564 bytes; normal RAM 53,940/73,728; pool 311,224/368,640.
See [release record](releases/0.5.md) for the exact tests and remaining physical
limits.

This Felucca-based image has direct startup, no extra legacy boot stub or SAFE
MODE. A completed V15 bridge replaced the legacy app before 0.5. If an update
is interrupted, follow [INSTALL.md](INSTALL.md) and use the same package to
finish a resumable update. A dark unit with no USB can require sudo-only ROM
rescue by Will. Never infer rescue availability from the old firmware's stub.

## Held-chord PANIC diagnosis and repair candidate — 2026-10-15

Will clarified in message 19302 that PANIC cuts off held chords. The second
physical capture, `physical-pad-20261015-2004.wav` and matching `.json`, verifies
physical-pad audio and MIDI output: 2,644,992 stereo frames at 48 kHz in 55.088
seconds, no stream flags, peak 3829/32768, RMS 382.43. All captured note messages
are on MIDI channel 1. The opening buffered messages contain note-offs and one
panic CC triplet at 0.063 seconds; there are no subsequent panic CCs while the
reader remains open. Will's playing is captured for approximately 15 seconds.

A scratch host reproduction against the **unchanged release source** holds pad
7 for 20 simulated seconds with `usb.config=1`. With no host reading output,
PANIC occurs at 6640, 13188 and 19829 ms. The physical pad remains held while
logical held ownership becomes zero; the input queue is empty. With a reader
consuming output, the same simulation has zero panics and retains the chord.
Reproducer: `<scratch>/task-2450/repro_midi_stall.c`.

Cause: internal clock messages accumulate in the 64-packet USB ring plus
256-packet app spool. App **output** overflow sets the **input** overflow flag,
which causes full musical panic. This explains why opening a MIDI input on the
Mac suppresses the failure; USB configuration alone does not mean a host app
is consuming MIDI. The hardware evidence supports this diagnosis; the repaired device was
subsequently accepted as recorded below.

The candidate changes only the ChordBoy sound adapter:

- Omit fresh clock pulses while MIDI output has a backlog.
- If musical traffic exhausts the spool, discard pending output and send
  sustain-off/all-notes-off/all-sound-off on all sixteen MIDI channels before
  subsequent events. Do not replay discarded attacks or clear local voices,
  pad/raw-note claims, input events or motion.
- Keep input-overflow, explicit button and external-clock-loss panic behavior.

Targeted UBSan regressions pass: a held pad survives a 20-second unread host;
musical output overflow preserves local ownership and sends all-channel cleanup;
normal release still clears local/host notes. The full `tools/chordboy_tests.sh`
passes, including input/output, motion/persistence/banks, backup, composed DSP,
FX, renderer, identity and emulator/all-ten-bank checks. Lenovo device build and
offline package repack/factory-payload checks pass. No new loader, HAL, storage,
OTA, identity or schema change. The display remains ChordBoy 0.5 / FM-1_938.

Repair package (subsequently approved, installed and accepted below):
`./build/chordboy.fwsc`

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| Candidate package | 610,090 | `36228ccbb88e50306d5b5d61715991a0022918b20ff04c0904f28c79d64e4e4c` |
| App | 350,932 | `b080226592c7890815b60ed9841c23229bef9a8af44d995190b482c61d5c90a8` |
| Loader (unchanged) | 6,934 | `d578658e22250ad9c1616fe082671c2fec115e84f249b9e75973895270746203` |

App increase: 108 bytes. Normal RAM unchanged at 53,940/73,728 bytes;
pool unchanged at 311,224/368,640. App capacity remains 581,564 bytes.
Evidence in this worktree's `build/`: `task-2450-shell-test.log`,
`task-2450-chordboy-tests.log`, `task-2450-candidate-build.log`,
`task-2450-package-test.log`.

Device writes stayed paused at this boundary, pending Will's approval of the
concrete repair. The plan was a fresh 0.5 backup, direct 0.5-to-0.5 update under
caffeinate, exact saved-data comparison, and held-pad acceptance with no MIDI
reader. The loader/head/storage layout was unchanged.

## Approved repair installation — 2026-10-15 20:13–20:16 UTC

Will approved the exact candidate in message 19309, answering question 19308.
The worktree package and retained copy
`~/fm1-backups/task-2450/chordboy-0.5-panic-fix.fwsc` were rehashed;
both match `36228ccbb88e50306d5b5d61715991a0022918b20ff04c0904f28c79d64e4e4c`.
Source is `311b5e0af95f5dcffb440411a17e7e470a56d8e1`.

New backup `chordboy-0.5-before-panic-fix.json` validated all 21 records.
The new installer installed the repair directly over 0.5 with `--yes` under
`caffeinate -dims`, no force. Exit 0, `done: the FM-1 runs FM-1_938`.
A separate `--info` confirmed running `FM-1_938`. Durable install output:
`~/fm1-backups/task-2450/panic-fix-install.log`.

Fresh `chordboy-0.5-after-panic-fix.json` matches **every object and the whole
file** in the pre-repair backup, SHA256
`418ed03ed1804e1d0298a241809410ddfb54fa02e2489eea9e034f06b9395fd6`.
No restore was needed. MY 0.4 KEYS is byte-identical to the original conversion.
The active bank had changed before this repair (all 27 recipes differ from the
initial restored snapshot); that pre-update active state was preserved exactly.
Only object 0 differs from the initial post-migration backup. Do not overwrite
Will's current keys merely to make them match the retained user-bank snapshot.

## Final acceptance — 2026-10-15 22:52 UTC

Will answered the requested 20-second held-pad/no-MIDI-reader check in message
19324: “awesome, it all worked”. This closes the reported PANIC/cutoff issue
and completes installation acceptance. The display/version, ten factory banks,
MY 0.4 KEYS and recalled keys had already been confirmed in message 19294.

The follow-up passive capture is retained as
`repair-acceptance-20261015-155308.wav` and matching `.json`. It created no MIDI
client for the first 37.072 seconds, then opened input. It recorded 3,417,600
stereo frames at 48 kHz (71.2 seconds of samples, 72.129 seconds elapsed), no
stream flags, but zero audio. All 40 channel-1 note messages arrived together
at 37.218–37.220 seconds, consistent with buffered output; no panic CCs appeared.
This capture does **not** independently prove a live held chord or continuous
sound after the repair. Final held-chord acceptance rests on Will's explicit
confirmation and the passing blocked-host regression. Earlier sample-counted
USB audio and physical-pad channel-1 MIDI/audio checks remain the signal evidence.
No further device writes were performed.

Use the repaired package hash above for future installs; the original task-2449
package/archive remains historical evidence and has the MIDI-congestion bug.
Hardware CPU load and stack high-water were not instrumented by this task.

## PATCHBOY MIDI Out installation — 2026-10-17 03:35 UTC (task 2488)

Will asked for the install in message 19451 (“Can u put it on the fm1 please
its connected”). Package built from `e381ae0`, retained at
`~/fm1-backups/task-2488/chordboy-0.5-patchboy.fwsc`; worktree and
retained copy both hash to
`6b006db64c38fe0cd62dc13cd0fa2b4b26dc1d39a0b87147ec964847c913c0b2` (610,090 B).

`before-patchboy.json` validated all 21 records and is byte-identical to the
accepted `chordboy-0.5-after-panic-fix.json` (SHA256 `418ed03e…fd6`).
Direct 0.5-to-0.5 install with `--yes` under `caffeinate -dims`, no force:
exit 0, `done: the FM-1 runs FM-1_938`. Log: `patchboy-install.log`. One
`--info` confirmed `FM-1_938 [running]`. `after-patchboy.json` matches every
object and the whole file. No restore needed. MIDI Out stays at its saved value
(On); PATCHBOY is chosen in Options. On-device PATCHBOY channel routing has not
been captured by this task; it rests on the host/emulator tests until Will
plays it into the OP-XY.

## Sequencer installation — 2026-10-17 (task 2488)

Will asked for the install in message 19467. Package built from `9531675`,
retained at `~/fm1-backups/task-2488/chordboy-0.5-sequencer.fwsc`;
worktree and retained copy both hash to
`460167b30f20f5fc50914b1cd07a88a53b24df82ede42c306f93667aae45abad`.

`before-sequencer.json` validated all 21 records; versus `after-patchboy.json`
only object 0 differs (Will's key edits since). Object 1 (session) was empty in
both. Direct 0.5-to-0.5 install with `--yes` under `caffeinate -dims`, no force:
exit 0, `done: the FM-1 runs FM-1_938`. Log: `sequencer-install.log`. One
`--info` confirmed `FM-1_938 [running]`. `after-sequencer.json` matches all 21
prior objects and adds object 5 (CBSQ, 1,134 B): 17 empty 16-step 1/16
sequences, since the project-3 sectors held no valid CBSQ record. On-device
sequencer playback has not been captured by this task.

## Private BLE MIDI build on Will's unit — 2026-10-17 (task 2488)

Will's FM-1 now runs a **private, unpublishable** build that links JieLi's closed
Bluetooth libraries (never distribute it). Branch `task/2488-ble-b` (merge
`e5cfcad`: BLE route B + main `a16e2c1` sequencer/PATCHBOY/MATRIX). Package
`~/fm1-backups/task-2488/chordboy-ble-hw5-matrix.fwsc`, SHA256
`868166232b953b99cc1f28705c9fe2955d158b1e551b14684948270a40d4dad9`. All 22 saved
objects unchanged across every BLE install (backups `before-ble-*.json`).

Bluetooth is off at boot and never persisted. USB SysEx `F0 22 24 35 70 01 F7`
(after >= 30 s uptime and a clean bootguard) starts JieLi's FreeRTOS, patched to
run on CPU0 only, plus the controller and the no-pairing BLE-MIDI peripheral
"ChordBoy FM-1". `70 00` reboots to BT-off; flash writes, backups and updates are
refused while BT runs (OTA/UBOOT requests reboot to BT-off first). Status `72`,
retained diagnostics `73`, pad injection `71`: see the branch's docs/BLE.md.
Hardware results: kernel-only, controller-only and full modes run stable;
advertising reported for > 58 minutes with pads/USB unaffected. Mac-side end-to-end now verified (below). To return to the public build, install
`chordboy.fwsc` from main (turn BT off first or the unit refuses the backup).

**Update — hw8, end to end verified (2026-10-17).** Current package
`~/fm1-backups/task-2488/chordboy-ble-hw8.fwsc`, SHA256
`ab1cd57d6602c811d5017caded590dac0da327ecd91eb62bf459463b58ac2b8b`, branch
`task/2488-ble-b` commit `2617d8d` (includes main `a16e2c1`). After Will granted
macOS Bluetooth permission, the Mini (bleak/CoreBluetooth) saw "ChordBoy FM-1" at
-62 dBm with the BLE-MIDI service, connected (MTU 185) and subscribed. Three
connect/disconnect cycles × {3 pad chords, 20-pad burst, held chord}: BLE note
messages identical to USB every time (26/172/22), 0 drops, 0 rejected
notifications; BLE input (Mac writes C4 on/off, CC64 on/off) received 6/6 per cycle
with no USB/BLE echo. Fixes found on hardware: uninitialized SDK log and CRC
mutexes skipped by the selective SDK startup; a 20-byte (not 21) connection
callback left ATT TX uninitialized; TX timer stalls after reconnect (coalesced
wakes + app-clock fallback). hw8 adds Options › Bluetooth (OFF / WAIT / ON /
CONNECTED, never persisted) and a BT indicator; the panel control and actual sound
from BLE input were not observed remotely. Logs/scripts:
`/Volumes/2TB_WD/todoboy/scratch/task-2488/ble/p3-b/` (`e2e_ble_midi_hw8.py`,
`e2e-hw8.log`, `hw6-diagnostics.py`).

**Update — Color Splash, readability pass, easy FX and button remap installed
(2026-10-17, task 2496).** Will's FM-1 runs the private bundle
`task/2496-ble` (= `task/2488-ble-b` hw8 BLE + main `589e4f4`: Color Splash,
2x patch/bank/option lists, K1–K4 sends in the patch browser, hold-FX/ENV/SEL/LFO
named functions, ARP and SEQ buttons, ALGORITHM quality dial, Kid Mode screens).
Package `~/fm1-backups/task-2496/chordboy-ui-splash.fwsc`, SHA256
`34ddd5c2e424a8584a4e54358ea723ad490dff836730de7a7e9bf9972230db70`, identity
FM-1_938; BLE build image 554,840 B, RAM 62,560 of 73,728 B, pool 336,144 of
368,640 B, all gates pass; host suite green. Bluetooth was off (status state 0)
before the flash. Backups `before-ui-splash.json` / `after-ui-splash.json`
(23 objects) are byte-identical; vs the hw8 backup only objects 0 (bank) and 5
(sequence) had changed through Will's own playing. Installed with Will's go-ahead
(message 19661). Private BLE build: never distribute.

**Update — Kid Mode removed; Kid-free bundle re-installed (2026-10-17, task
2496).** Will decided Kid Mode is a separate firmware with its own codebase
(`~/code/kidboy-firmware`, forked at `4cdb22e`); main `7e2eb22` reverts every
Kid Mode commit. The unit was re-flashed with the Kid-free private bundle
`task/2496-ble` (`ed9147b`): `~/fm1-backups/task-2496/chordboy-ui-splash-nokid.fwsc`,
SHA256 `e42209deeab548a9838ab19dad5e6c55e6521c086ffdf61ae1647bc39f941d1e`,
identity FM-1_938; BLE image 529,336 B, RAM 62,448 B, pool 336,144 B, all gates
pass; host suite green. Bluetooth off before the flash; backups
`before-nokid.json` / `after-nokid.json` (23 objects) byte-identical. Private
BLE build: never distribute. Installing the future Kidboy firmware replaces
ChordBoy on the unit; this package is the way back.


## Sequencer-follow home screen installed — 2026-10-18 UTC (task 2496)

Will requested that the home screen follow the sequencer's active chord and
said the device was connected and ready (message 19812, following the install
authorization in 19661). Public source `1343deb` makes the chord name,
modifier chips, note ledger and Color Splash use the sounding sequencer step
when no physical key is held. The piano continues to show actual output pitches.
A held live key takes display priority; releasing it returns to the sequencer.
Ties retain the chord; rests return to the selected-key preview. Playback never
changes the key selected for editing. Kidboy remains a separate firmware.

Private BLE source `d1f1dbc` includes that public change and the existing hw8
Bluetooth implementation. Retained package:
`~/fm1-backups/task-2496/chordboy-seqfollow.fwsc` (610,090 B), SHA256
`dd0fdf356fc9e9b70cd97413c7e6d6b2a4da2b381b0990b13766142e189cfc33`.
Target gates pass: app 529,368 B; RAM 62,448 / 73,728 B; pool
336,144 / 368,640 B. Private BLE package: never distribute.

The preceding worker session stopped during stage one. On resumption, one
identity check found `ota-FM-1_900` in the update loader. Following INSTALL.md,
the exact same package was served under `caffeinate -dims` with `--yes`,
without force. Installer exit 0, returning handshake `FM-1_938`.
Evidence: `seqfollow-install.log` and `seqfollow-resume-install.log` in the
backup directory above. Validated `before-seqfollow.json` and
`after-seqfollow.json` contain all 23 objects byte-identically; no restore
was needed.

The ChordBoy host checks pass, including sequencer app behavior, piano pixel
membership, Color Splash, BLE and WASM. An additional UBSan composition check
verified exact chord labels, modifiers, voiced ledger/palette notes and sounding
piano pitches across different chords, ties, rests, live-key override/release
and stop. Full host runner log: `/tmp/chordboy-2496-seqfollow-host.log`;
the inherited Felucca section stops at its existing missing-baseline requirement
(`run ./build.sh first`). The physical display has not been observed remotely;
installation and saved-data readback are verified.
