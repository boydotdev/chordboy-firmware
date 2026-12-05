# ChordBoy shell controls and platform safety

Task 2444 replaces Felucca's musical application with the composition in
`firmware/chordboy/firmware.c`. This is an integration shell: pad events call
the portable core interface. It was developed against the foundation stubs, then
rebased onto task 2443’s landed core for final build and tests.
Task 2445 connects performance editing; see [PERFORMANCE.md](PERFORMANCE.md).
Task 2446 implements scheduling and the manual wheel; see PERFORMANCE.md.
Task 2448 supplies the pixel UI, browsers and focused envelope editor. MIDI input plays the same part.
No chord tables, voicing logic, Felucca patterns or sequencer run in this shell.

## Panel events

`panel.c` remains unchanged. Its validated label-to-matrix permutation and encoder
signs feed `cb_input_panel()`. A key's stable pad id is 0–26, root MIDI **53+id**
(F3–G5); releases carry that same id. Encoder deltas are **detents**, clockwise
positive: Felucca HAL resolves the four quadrature transitions per click.

| Control | Event / current shell action |
| --- | --- |
| 27 piano keys | PAD_DOWN / PAD_UP → core press/release interface |
| FX | Performance DOWN toggles minor immediately; HOLD reverts that press's toggle and opens FX |
| SEL (Felucca label SCL) | Performance DOWN toggles b7 immediately; HOLD reverts and opens BANKS |
| ENV | Performance DOWN toggles maj7 immediately; HOLD reverts and opens the focused envelope editor |
| LFO | Performance DOWN toggles 9 immediately; HOLD reverts and toggles LATCH |
| GLO | Clean TAP opens Options; first + FX opens part FX; first + LFO toggles LATCH; first + SEQ opens BANKS; with PRESETS selects engine |
| HOME | Clean TAP returns to performance from any app page, also with pads held |
| SAVE | HOLD saves session; on FX/editor/browser, TAP keeps a user patch; on BANKS, HOLD stores keys (second hold confirms overwrite) |
| EDIT | Opens the focused envelope editor; on FX, clean TAP undoes patch FX |
| SEQ | Clean TAP opens SEQUENCE, recording disarmed |
| PLAY | Press starts/stops the sequencer; in BANKS, LOAD |
| ARP | Clean TAP toggles ARP/off outside BANKS; HOLD opens arp controls until release. In BANKS, press UNDOs the last load |
| REC | On BANKS, two clean taps within 3 seconds CLEAR a user slot. Elsewhere TAP opens SEQUENCE armed (again: disarm); in SEQUENCE two HOLDs within 3 s clear the steps |
| OCT+ | Clean TAP toggles ARP/off; HOLD opens arp-parameter view |
| OCT− | Clean TAP cycles STRUM → NONE → off; HOLD opens strum view |
| Both OCT buttons | Immediate PANIC; continued hold enters platform UBOOT as below |
| SELECT | No physical pad held: tempo 40–240 BPM. In performance with a pad held: manual strum wheel (PERFORMANCE.md) |
| PRESETS | Factory and user patches in current engine; on FX, changes FX page |
| GLO + PRESETS | Signed ENCODER delta; engine selection |
| K1–K4 | Detents edit selected pad OCT/SPREAD/INVERSION/VOICING in performance; Distortion/Chorus/Delay/Reverb sends in PATCHES; four labelled FX values on the current FX page; attack/decay/sustain/release in the focused editor; held ARP/OCT edits the corresponding motion row |
| ALGORITHM | Performance: signed detents step major, add9, maj7, maj9, 7, 9, sus4, 9sus4, minor, m(add9), m7, m9, m(maj7), m(maj9), m7b5, dim7, then wrap; edits selected key modifiers |
| MASTER pot | Original Felucca master curve, boot reading and main-loop smoothing |

The three large selectors are encoders, not additional momentary switches on
this platform. All 14 actual buttons and seven encoders are translated; none
retains a hidden Felucca track, project, sequencer, song, looper or scale action.
The ChordBoy chord-step sequencer is new code (`seq.c`), described below.

## Sequencer contract

`seq.c` is pure: a step is key 0–26, rest (0xFE) or tie (0xFF); length 1–64;
rate 1/4, 1/8, 1/16. The player presses and releases keys through the core at
the audio control boundary, before motion sync, so ARP/STRUM, PATCHBOY channels
and ownership are unchanged. It never moves the selected key. A key the player
physically holds, or one latched/ringing before the sequencer pressed it, is
not released by the sequencer; a key the sequencer is playing is not released
by its physical key-up until the next step. Panic forgets sequencer ownership;
an explicit PANIC also stops playback. Internal clock sends 0xFA/0xFC on
start/stop. External clock arms on PLAY and restarts at step 1 on each
running edge. Bank load/store, autosave, USB restore and flash writes are
refused while it plays.

A **clean tap is strictly under 250 ms**. Release at exactly 250 ms is not a tap.
A hold opens at the configured hold threshold (400 ms initially, minimum 250).
For tap/hold navigation, the 250–399 ms interval is intentionally neither action
at the default threshold. The four modifier DOWN toggles still happen immediately.
Their HOLD reverts the bit on the key changed at DOWN, even if selection moved,
then opens the named function. On other pages HOLD acts without a chord edit.
GLO-first FX/LFO combinations consume the named hold, so LATCH never toggles twice.
Another button, a pad interaction, or any encoder movement while pressed consumes
the tap (HOME/GLO/SEQ and FX SAVE/EDIT taps remain available with pads held). The hold event occurs once; unsigned time differences work across
32-bit millisecond rollover. Both OCT buttons consume both taps. The 128-event
queue publishes complete events. Overflow discards the broken stream and delivers
an out-of-band PANIC before more music, so a dropped release cannot hang a chord.
Only the audio control boundary edits the core, sound part and MIDI ownership.
HAL edge latches also preserve a press/release completed during screen drawing.
Main-loop sampling/queue publication and screen snapshot copies use short IRQ-off
windows; HAL encoder reads run outside those windows because their locks enable
interrupts unconditionally.

## Sound and MIDI

One private Felucca part (part 0) uses its shared voices, engine memory, insert,
chorus/delay/reverb sends, master and overload shedding. The other three private
DSP parts are muted and never receive notes. Polyphony/voice stealing stays
Felucca's; logical ownership survives a stolen voice. Engine-specific caps,
latch semantics and overflow policy are in PERFORMANCE.md. The initial patch is
ANALOG / SOFT PAD. Engine order is ANALOG, PHASE, LOFI, SAMPLE, VOICE, TRIO,
WHEEL, GRAIN, PHYS, FM6. PRESETS skips factory patches marked mono; all selected
patches use POLY. DRUM, NOISE, retired DIGITAL and SLICE are excluded from the
performance browser. Sound changes panic owners and use Felucca's four-block
engine fade. User patches follow factory choices within their engine. A modified
patch requires a second PRESETS turn to discard edits; HOME cancels.

Felucca's complete sound editor cannot be included independently: `ui.c`,
`ui_input.c`, page/menu globals, track selection, undo and project actions are
interdependent. Including it would restore the dropped application. EDIT therefore
opens a focused four-knob attack/decay/sustain/release editor using Felucca parameter descriptors. These edits preserve held ownership, mark the patch with `*`, and use the existing user-patch SAVE/overwrite/discard path. Returning a value to its starting value clears its edit indication. On FX, EDIT still undoes only patch FX. The
ChordBoy-owned FX editor, user patches and their save/backup format are described
in [SOUND.md](SOUND.md). The validated
`cb_output_sound()` parameter adapter already accepts one engine's Felucca P_*
values, and `cb_output_globals()` accepts bounded GP values for later controls.

Chord sink ownership is counted per pitch for local sound and outgoing USB MIDI
separately. Pads default to channel **1**; the settings adapter can choose another
channel. MIDI Out MATRIX (`midi_out` 3) sends voice *r* on every destination whose
voice mask includes it (8 destinations: channel + 8-bit mask, `cb_route_t`).
Claims are counted per channel and pitch, so merged voices share notes safely;
any routing change releases notes on the old routing first. ROUTING view:
Options › MIDI Channel row + OCT+ tap (MATRIX only); SELECT destination, K1
channel, K2 voice cursor, K3 toggle. MIDI Out PATCHBOY (`midi_out` 2) sends a pad note's chord voice *r* on
channel+*r* mod 16. `cb_motion_voice()` gives *r*, and the adapter records it at
note-on so off and retrigger use that channel. Claims are counted per voice
channel and pitch. Incoming USB and TRS notes have distinct source/channel/note owners,
play the same part, and are **not echoed** to USB. Sustain is source/channel
specific; bend (±2 semitones), mod wheel, expression, channel pressure and channel
all-notes/all-sound-off reach the part. PANIC clears sustain, raw and pad claims,
local voices, bend and pending local/USB output, then sends CC64=0/123/120. Raw
input defaults to omni. **TRS is input only**: FM-1/Felucca has no TRS output
jack/driver; no imaginary output path was added.

Internal tempo defaults to 120 BPM and emits USB F8 at 24 PPQN. External USB or
TRS source selection uses Felucca's measured tempo, pulse interpolation and
Start/Continue/Stop behavior through private compatibility hooks; no sequencer
runs. Other-source realtime is ignored. An external-clock gap over 500 ms stops
and panics. `clock.h` exposes per-control-block elapsed scheduler frames, measured
beat length and running state (internal clock always advances). MIDI input loss
also panics. USB output congestion does not silence local voices: delayed clock
pulses are omitted, and musical-output overflow clears only the downstream MIDI
stream with cleanup on all channels. See PERFORMANCE.md. USB master audio capture retains the original UAC1 44.1/48 kHz path;
it is recording output to the host, not host audio playback into the synth.
CDC console commands are compiled out by default; upstream baseline mode remains.

## Safety and update entry points

| Path | Preserved behavior |
| --- | --- |
| Power on holding physical OCT− + OCT+ (raw matrix bits 0/1) | Hardware calibration after the input scan starts, before performance input is enabled. This raw gesture works even if learned labels are wrong. Teach 14 button labels and seven clockwise encoder directions. Any piano key or 30 seconds idle cancels and restores the previous table. |
| Both calibrated OCT buttons during operation | Immediate musical panic. A warning appears after 2 seconds; continued hold beyond 5 seconds stops audio, detaches USB and enters the chip's UBOOT update mode with RAM intact. Releasing cancels the countdown. |
| USB soft key `F0 22 24 35 7D F7` | Unchanged USB parser requests UBOOT; main stops audio/detaches and enters the original HAL routine. |
| M-UPGRADE handshake / `F0 22 24 35 7F F7` | Portable `ota.c` and USB packetizer unchanged. Reports FM-1_938; stages the loader only within 0xE0000–0xE4FFF, validates board/package size, commits only after host success, clears bootguard pending before intentional reset. Main services handshakes continuously. |
| Interrupted update | Unchanged loader (`FELUCCA-LOADER-1`, ota-FM-1_015, PID 0002) resumes verified-sector installation through Felucca's existing protocol. No new boot stub. |
| Failed boots | Original `.noinit` bootguard counts resets before the first 30 seconds. Two failed starts enter UBOOT. Successful uptime clears pending/failed; intentional update/rescue resets clear pending first. |
| Watchdog, fault, stack/bus/write/PC guards | Original HAL and startup retained, watchdog armed first, timer watchdog service kept, fault screen stops audio and resets after four seconds. Second core is halted at reset; it is linked but never started by this one-part shell. |
| Wrong NOR JEDEC identity | Flash writes disabled; performance remains RAM-only. |
| Flash-busy code / USB audio deadlines | Original RAM flash routines, guarded storage ranges, DMA silence, nested TIMER5 input/UAC service, audio control cadence and overload shedding remain. Build gates still audit RAM calls, MMIO and headroom. |

Calibration survives cold boot using storage.c's CRC/commit-last A/B settings
object at 0xFC000/0xFD000, with a temporary **32-byte tagged payload**:
bytes 0–2 `CBC`, byte 3 version 1, bytes 4–17 button permutation, bytes 18–24
encoder permutation, bytes 25–31 signed directions. `panel_init()` validates the
entire table before use. Old Felucca settings are not deserialized. Task 2447
keeps this calibration record separate from the portable session schema, preserving
it across all bank/session saves. Bank and session persistence is now implemented;
see [PERSISTENCE.md](PERSISTENCE.md) for quiet timing, storage pairs, Options,
SAVE/revert and the host USB backup/converter commands.

No FM-1 was contacted, enumerated or flashed during shell implementation. The
backup → official V15 → release install route remains in `INSTALL.md`.

## Simulator and capture

After generation/device build creates `build/gen`, run:

```sh
./tools/chordboy_tests.sh
./tools/chordboy_host.sh build/chordboy-screen.png
sh web/emu/build.sh --app chordboy
node tests/chordboy_emu_test.mjs
node tools/chordboy_capture.mjs build/chordboy-wasm-screen.png
python3 -m http.server 8000 --directory build/chordboy-emu
```

The native and browser versions include the same `firmware.c`, app, core, sound,
clock and LCD/gfx drawing. The host's framebuffer is 240×240, panel-order RGB565;
PNG capture converts its byte order. The browser harness exposes all buttons,
encoders, 27 keys, sound enable and PNG download. Headless WASM exports are in
`web/emu/chordboy_web.c`; `tools/chordboy_capture.mjs OUTPUT.png events.json`
replays key/button masks, signed encoder moves, MIDI and requested audio frame
counts (see its source for the small JSON schema). The core can be swapped from
stub to real implementation without another simulator adapter. There is no real
USB, TRS hardware, flash persistence, update/rescue or calibration workflow in the
simulator. Hardware safety is covered by unchanged platform tests and device
build checks, not claimed as an emulator feature. Felucca's original browser
build remains `sh web/emu/build.sh --app felucca` (also the no-argument baseline).

## Bank library (task 2453)

SEL hold (or GLO first + SEQ) opens the ten factory banks plus sixteen user slots. SELECT scrolls, PLAY
press loads, ARP press undoes the last load, HOME returns. Held/latched/let-ring
pads reject load/undo with CB_BUSY; release them or PANIC, then retry. A selected
bank does not audition: pads continue to play current keys. Loads queue until
quiet and then follow the regular autosave path.

On a user entry, hold SAVE to STORE; occupied slots require a second separate
hold within three seconds. REC needs two taps within three seconds to CLEAR.
Scrolling, leaving the page, or timeout cancels the confirmation. Factory slots
are read-only. Session SAVE elsewhere, GLO+SAVE, GLO+FX, FX-page SAVE, OCT motion
and every platform safety/rescue gesture retain their existing owners.

The performance header shows the origin bank name plus `*` when the current
contents differ. Explicit session SAVE persists that origin. BANKS fields in
`cb_screen_t` and the exact flash/USB map are documented in [BANKS.md](BANKS.md).

## Pixel display

The S02 splash lasts 1.2 seconds and local buttons, keys or encoders skip it.
After 60 seconds without local input or owned notes the performance view shows
the static S02 idle art; local input or incoming owned MIDI notes wakes it.
Color Splash adds a chord-coloured glow behind the home screen. Motion Off
freezes the current mascot frame and the glow’s drift and bloom. Active bob changes every 220 ms;
idle eyes blink briefly once per 3.2 seconds. A released pad keeps a grey chord
preview and READY, with the piano lights off. Note names include actual octaves,
and a warm arrow flags pitches beyond the two-octave piano window.

PRESETS and GLO+PRESETS show five actual patch/engine choices with the current
choice highlighted. F/U distinguish factory and user patches. Banks have their
own factory/user rows, empty/corrupt status, overwrite/clear confirmations and
LOAD UNDONE feedback; their existing single-ARP undo gesture is unchanged.
Highlighted banks do not audition: only PLAY loads one, preserving task 2453's
ownership rules. FX remains ChordBoy's INSERT/INSERT MIX/SENDS and global FX
pages, with four labelled values and gauges. Global changes use session SAVE.

`./tools/render_chordboy.sh` writes review PNGs and the 2x nearest-neighbour
`design/chordboy/sheet.png`. It uses the shared host HAL and the actual firmware
renderer; fixture state is clearly constructed in `tests/chordboy_draw_test.c`.
The interactive native/WASM simulator uses the same input and display code.
The untouched crash/calibration/update safety screens retain Felucca rendering.
