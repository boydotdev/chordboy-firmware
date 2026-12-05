# Performance integration (task 2445)

Historical integration notes, followed by the implemented motion contract.
Use MANUAL.md and SOUND.md for final 0.5 controls; bank buttons and FX pages
supersede the early placeholder/inert descriptions below.

The shared device/native/WASM app now plays physical pads through the core and
owner-counted local/USB sink. Initial focus is silent physical C4 (pad 7).
FX/SEL/ENV/LFO press toggles minor/b7/maj7/9; button-up is inert. K1 clamps
OCT -3..3, K2 clamps SPREAD 0..3, K3 wraps inversions by the styled tone count,
and K4 wraps all eight voicings. Each detent is one step, with bounded arithmetic
for the entire signed int16 delta range. Only the selected memory changes;
core diffs preserve other owners and common tones. Actual changes dirty the
bank; silent edits update the preview without note output. Physical identity
always controls release. Core focus falls back to the newest remaining owner;
after the final release it stays on the last selected pad.

GLO must already be down before FX/LFO. GLO+FX opens a focused page of Felucca's
part FX parameters: K1 distortion, K2 chorus, K3 delay, K4 reverb (P_DIST,
P_CHOR, P_DLY, P_REV, original DSP and ranges). This is the first Felucca FX
page's parameter group, rendered by the ChordBoy shell; including its complete
UI would restore dropped project/track dependencies. GLO+SEL/ENV stay inert.
GLO tap opens the Options placeholder for task 2447. HOME tap returns to
performance from every app page, including while pads sound. The temporary
text screen shows chord activity, latch and the focused FX values; task 2448
replaces its presentation. These controls do not change the hardware safety paths.

## Latch and panic

GLO+LFO toggles session LATCH without editing a memory. When enabled, pad-up
clears the physical mask but retains that owner's notes. The next new pad-down
releases all retained owners whose physical keys are up, then plays the new
pad. Pads still physically down keep their independent chords. Repressing the
same released pad releases/rearticulates it. Latched selected-pad edits revoice
live. Disabling latch releases retained owners and keeps physically held ones.

Both OCT buttons, panel/MIDI input queue overflow, external clock stop/loss and sound
changes call app panic. Panic clears all logical/local/MIDI claims, raw sustain,
latch and pending transport, and preserves bank, dirty state, selected focus and
performance mode. Existing physical holds do not restart until a fresh down edge.
Both OCT taps are consumed, including a continued hold through the hold threshold.
The platform's longer both-OCT rescue gesture remains intact.

`cb_core.held` includes latched sounding owners. `cb_physical_pads` and snapshot
`held_pads` describe actual fingers; snapshot `sounding_pads` includes latch.
Task 2446 should use the physical mask for manual-wheel targeting/fallback and
route the core sink through its scheduler. Scheduler modes still only update
settings/screen in this task; automatic arp/strum/NONE gating is task 2446.
Snapshot `sounding` is the selected owner's logical notes; `owned_pitch_bits`
is the union of pad/raw local claims, including voices stolen by DSP. These are
ownership indicators, not a claim that every pitch has a physical voice.

## Polyphony and overload policy

The largest actual voicing is five unique pitches (CB_MAX_NOTES remains eight
for capacity). Three disjoint five-note chords demand fifteen voices. Felucca
keeps its existing allocator unchanged:

| Browsable engine | Local voice cap |
| --- | ---: |
| ANALOG, PHASE, LOFI, SAMPLE, TRIO, WHEEL | 8 |
| FM6 | 6 |
| VOICE | 4 |
| GRAIN, PHYS | 3 |

The shared budget is eight. On exhaustion, the allocator reuses a matching
pitch/free voice, otherwise steals the oldest released voice, then the oldest
held voice while protecting the lowest held bass. Only local DSP is stolen.
Logical/core and outgoing MIDI claims remain complete. A stolen note stays
logically owned until its normal release; it is not automatically resurrected
when a voice frees. Releasing a stolen pitch cannot release an unrelated pitch
that reused its voice. Shared pitches turn off only on their last owner.

The upstream USB output ring is 64 packets. A new bounded 256-packet app spool
holds multi-pad bursts and a full 128-pitch panic plus CC64/123/120; each control
block drains into available upstream slots. A configured host may stop reading
MIDI even while USB remains connected. New clock pulses are omitted while the
output has a backlog; they must not fill the spool and stop local chords. If
musical traffic itself overflows the spool, discard pending output and enqueue
CC64/123/120 on all sixteen channels before subsequent events. An already
submitted USB packet precedes this cleanup. Lost attacks are not replayed;
local pad/raw-note ownership and scheduling continue. This bounds output and
avoids stuck external notes without treating output congestion as input loss.
Explicit panic still clears stale queued traffic BEFORE queuing owned note-offs
and cleanup CCs; subsequent blocks drain them.
No loop waits for USB and no allocation occurs. USB disconnection drops queued
traffic. No TRS output exists on this platform.

## Save handoff for task 2447

**Implemented by task 2447:** see [PERSISTENCE.md](PERSISTENCE.md) for the current
A/B bank/session storage, quiet save guards, Options and USB backup path. The
following paragraph records the original performance-task seam.


SAVE HOLD sets a request at the control boundary. `cb_app_service()` takes a
short locked bank/settings/sound/FX snapshot, then calls the existing
`cb_persistence_save_bank()` and `cb_persistence_save_settings()` outside the
lock/ISR. Holding longer does not repeat it. The result returns to the next
control snapshot. Current stubs return CB_UNAVAILABLE and the screen says
persistence pending; no flash writes are implemented here. A successful bank
save does not yet acknowledge/clear dirty: task 2447 must clear only if the
committed snapshot still matches current edits. It must implement quiet/busy
save guards and preserve the CBC calibration record documented in CONTROLS.md.
`cb_platform_capture()` copies current part parameters and global FX, rather
than saving stale sound values from initial settings. Latch is transient and
is not added to the durable bank/settings format.

## Verification

`tools/chordboy_tests.sh` runs strict C99/UBSan input/output/performance streams,
the shared native DSP composition, identity tests and headless WASM smoke.
The performance stream test asserts channel 1 events for shared pitches,
multi-pad holds, selected held edits, octave then identity release, silent
edits, detent bounds/wrap, GLO order/consumption, HOME across pages, latch
replacement/disable/repress, panic preservation, main-loop save handoff and
27-pad arbitrary-order release. The native shell tests all ten engine caps with
15-pitch demand, release after stealing, 128-pitch USB bursts and panic, and
stalled-host overflow cleanup. Pure core goldens are run separately through
`tools/host_tests.sh --core-only`. Linux ASan+UBSan supplements macOS UBSan.
WASM probes expose selected/physical/sounding/latch/view/octave/pitch state
without requiring JavaScript to know C struct layout. Capture scripts still
use the shared actual firmware drawing path. No FM-1 is contacted or flashed.

## Motion and manual strings (task 2446)

`motion.c` is a new portable scheduler; it receives the core's sorted logical
chords and emits owner-counted output. The core's sink is intentionally empty
in the app: core ownership describes chord recipes, motion ownership describes
notes actually claimed by each pad. Reconciliation after each queued event
preserves down/up and same-pad latch re-presses within one control block.
Plain block chords still diff common tones without retriggering other owners.

OCT+ taps toggle ARP/off; OCT− cycles STRUM/NONE/off. Only performance-view
clean taps act musically. Both OCT consume both taps and future hold events,
including releasing one half before the hold threshold. A knob or key sampled
on the OCT release boundary also consumes its tap. Held OCT + K1–K4 edits the
parameter row immediately, without waiting for the hold event. Parameter edits
never dirty the chord bank.

ARP rate indices 0..7 are 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T.
**The fresh default is index 2 (1/8)**. Patterns 0..5 are Up, Down, Up-down,
Random, As-played, Chord-repeat. The core emits sorted voiced order, so
As-played matches Up. Up-down does not repeat an endpoint. Range expands by
0/12/24 semitones, sorts, clamps and deduplicates actual pitches; up to 24
slots are reserved. Gate is 1..200% of a step, including overlapping claims.
Sub-sample division remainders carry between steps to avoid long-hold drift.
Rate clamps 0..7, pattern wraps, gate moves by five percentage points and
clamps, range clamps 1..3. Defaults are 1/8, Up, 70%, 1 octave.

STRUM makes one finite sweep, accumulating notes until pad release. Direction
0..2 is Up/Down/Alternate and clamps at either end. Alternate flips on each
started or restarted gesture. Speed changes by 5 ms/detent, clamped 1..1000,
and its sample interval is `beat_samples * reference_ms / 500`. Humanize moves
by five percentage points, 0..100: each interval receives bounded timing jitter
(+/- that fraction of its base interval), at least one sample, with unchanged
velocity and pitch order. Defaults are 40 ms, Up, 0%, Ring Off.

Let Ring is separate from Sticky/LATCH. It retains released automatic STRUM
owners, including unfinished sweeps, until the next physical pad press replaces
the released owners. Pads still physically down keep their voices. Leaving
STRUM or disabling Ring clears retained Ring owners unless Sticky also retains
them. Parameter/shape changes release and restart the affected automatic
schedules cleanly; manual targets remain suspended. Manual notes always stop
at physical release, even with either hold setting on. No loop or take exists
in this app yet; the inherited ARP/SEQ/PLAY/REC event roles remain inert.

The app consumes `cb_clock_frames()` rather than unconditionally consuming
rendered audio frames. Internal tempo advances at audio cadence; external
USB/TRS clock uses Felucca's measured beat and interpolation, freezes at its
pulse horizon, and panics after 500 ms loss or Stop. Tempo changes scale
remaining event/gate phases instead of finishing them at the old tempo. All
output happens at the bounded control boundary, with no allocation or audio
sample loop. Finite sweeps have at most 24 notes; repeating catch-up is capped
at 64 steps per owner for malformed host blocks. Device timing is quantized to
the control block (normally 32 frames), not sample-offset DSP events.

SELECT in performance targets the newest **physically held** pad and visibly
selects it. Releasing it selects the newest older physical pad, even with
Sticky enabled. Each pad has its own wheel position: strings 0,2,4,...; gaps
1,3,...; outer silent stops -1 and 2*n-1. The first turn starts at the low or
high string according to direction. Every crossed string explicitly
retriggers; reversing from a gap or outer stop replucks the adjacent string.
Further outward turns do nothing. Large signed deltas traverse the bounded
strings without drift. First wheel use clears that pad's automatic notes and
suspends its schedule until physical release; accumulated plucks then ring.
A shape edit updates the strings silently and resets their starting position,
while already plucked notes continue to ring until release. Other pads keep
their independent output. No held physical pads: SELECT sets tempo (40..240,
Felucca's current supported range). GLO and other views retain SELECT scope.

### UI/persistence handoff

The coherent `cb_screen_t` already includes mode, arp/strum parameters,
`held_oct`, physical `held_pads`, logical `sounding_pads`, selected recipe and
actual union `owned_pitch_bits`. Snapshot `bpm` reports the internal or measured external clock tempo.
New `manual_pads` identifies suspended owners
for overlays. `sounding` remains the selected logical chord, so the renderer
should use `owned_pitch_bits` for actual active pitch lights. The mode and both
parameter rows are global session settings; retain their explicit types and
index-2 arp default when completing persistence. Motion state, wheel positions,
Ring-retained masks and Sticky are transient and must not be serialized.
`CB_MODE_NONE` is a distinct value (3) in this clean-room settings schema;
there is no dependency on the former project's packed session byte.

### Motion verification

The strict C99/UBSan suite adds all eight rates, six pattern sequences,
range/clamp/dedup, 1..200% gates, fractional tempo changes, stopped clock and
uint32 time wrap. STRUM checks tempo-scaled finite timing, accumulating notes,
Alternate restarts and 200 deterministic 100%-humanize seeds. Wheel tests cover
both entry directions, one-note chords, every gap/edge reversal, INT16 deltas,
explicit retriggers, independent owners, physical targeting and release reset.
App tests cover mode cycles, silent NONE edits, parameter endpoints/defaults,
tap/hold/combo suppression, view/GLO scope, Sticky versus Ring, panic and new
press after suspension. Native DSP tests verify external-clock arp suspension,
pulse-driven resumption and clock-loss cleanup, alongside existing engine,
voice-stealing, USB overload and panic checks. WASM smoke remains green.
