# Sound FX and user patches

FX hold (or GLO first, then FX) opens the current sound's FX page. HOME returns to playing.
The patch name (with `*` when edited) and engine remain in the screen snapshot.
The performance screen also shows the patch name while playing.
K1–K4 edit by detents; SELECT **or PRESETS** changes FX pages, wrapping in either
direction. The last page is remembered while the device runs; initially SENDS.
The FX wheel gesture takes precedence over sound browsing and manual strumming.

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| INSERT | Type | A | B | C |
| INSERT MIX | Dry/wet mix | — | — | — |
| SENDS | Distortion | Chorus send | Delay send | Reverb send |
| GLOBAL CHORUS | Rate | Depth | — | — |
| GLOBAL DELAY | Synced time | Feedback | Colour | Return mix |
| GLOBAL REVERB | Room / Spring / Hall | Size | Damping | — |

The insert type list is OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASR, FLANG, CHOR.
SOFT/HARD/FOLD/FUZZ label A/B/C as DRIVE/TONE/LEVEL; CRUSH uses BITS/RATE/LPF;
PHASR/FLANG/CHOR use RATE/DEPTH/FDBK. OFF retains INS A/B/C. Labels, names,
formatted values, ranges and defaults come directly from Felucca's `params.c`
(`TP`, `ins_desc`, `GP`), including its nonlinear bits/rate and frequency formats.
A/B/C, mix and sends use raw 0–127; delay feedback stops at 120; types and synced
time use their descriptor enums. Delay time is always tempo-synced on this
platform: straight, triplet and dotted divisions, with Felucca's buffer cap.
There is no separate free-time/sync flag in its DSP.

Edits enter `cb_output_sound()` with a transient `live_fx` request or
`cb_output_globals()` at the audio control boundary. A live request changes only
FX targets and preserves voices, pad/raw-MIDI claims, sustain and schedules.
Continuous controls approach their targets by one descriptor unit per audio
control block, at most about 92 ms for a full 0–127 sweep at 44.1 kHz. Felucca's
insert wet/type fade and reverb model crossfade remain in charge of those DSP
transitions. Synced delay changes fade its return to zero before moving the tap,
then restore its return mix. The displayed and persisted values are the exact
requested targets, including during a glide. Full sound changes retain the
platform engine fade and the app's ordinary ownership panic.

## Edits, undo and keeping a sound

Patch INSERT and SENDS edits set `*`; playing, navigating HOME and changing
chord shape keep it. EDIT tap on the FX page restores all nine patch FX values
to the last loaded/saved state in one step, without releasing held notes.
Global FX are shared between patches: they set settings-dirty, do not set the
patch `*`, and are kept by session SAVE.

Outside FX, changing a modified sound with PRESETS or GLO+PRESETS first shows
**DISCARD EDITS? PRESETS AGAIN / HOME**. This first turn leaves the chord, sound
and edits intact. Another PRESETS turn confirms discard and loads in that
turn's direction; HOME cancels. Entering FX or making another FX edit also
cancels the prompt. On the FX page these wheels select pages, so HOME first
returns to the performance/sound browser before changing sounds.

SAVE tap on FX captures the whole current sound, including all nine patch FX
values, as a user patch. A factory source gets the first free U01–U32 slot and
a unique source-based name, beginning with suffix 2: `SOFT PAD 2`, then
`SOFT PAD 3`. Names fit Felucca's existing twelve printable characters; longer
source names are truncated to leave room for the suffix. PRESETS browsing puts
valid user patches after factory patches **within their engine**. GLO+PRESETS
selects engines as before. User patches load all sound parameters and exact FX,
with ChordBoy's POLY/no-platform-arp/no-platform-chord policy retained.

Saving an already loaded user patch asks **OVERWRITE Uxx? SAVE / HOME**;
SAVE again confirms, HOME cancels. If all slots are full, a factory source
proposes U01 with the same explicit confirmation. Page movement or another FX
edit cancels overwrite confirmation. No slot is replaced before confirmation.
SAVE and EDIT taps remain usable with a chord held. SAVE captures immediately,
then waits for releases, voice/effect tails and at least one second of quiet;
flash operations run only in the guarded main loop. The accepted save keeps its
captured values even if you edit again while it waits. Newer edits remain
modified when the older snapshot finishes saving. Flash failure keeps the old
slot and `*`, and reports failure; there is no automatic retry.

SAVE **hold** still saves the session (bank, settings, current sound and global
FX); GLO first + SAVE held one second still restores that session. Session SAVE
also keeps a patch that has never been made into a user patch, its source name,
its FX undo baseline and its modified state. User-patch SAVE does not store shared
global FX. This does not use chord-memory bank controls or their storage.

## Flash and backup format

The user-preset store is Felucca's **unchanged** `upreset.c` format: 32 records,
two 16-record banks, storage objects `OBJ_UPRESET0/1`, A/B sector pairs at
`0xDC000/0xDD000` and `0xDE000/0xDF000`. Each 3,080-byte payload starts with
LE32 `UPB1` (`0x31425055`), LE16 record size 192 and LE16 slot count 16. Each
192-byte record contains used `0xA5`, version 4, engine, parameter count,
twelve name bytes, 144 packed parameter bytes (`value + 64`), sixteen note bytes
and sixteen pattern-flag bytes. ChordBoy writes empty patterns and leaves the
category spare at zero; it writes all current parameters in P_* order, including
INSERT and SENDS. No custom record format or per-slot checksum was introduced.
The storage envelope supplies CRC and commit-last A/B protection. Invalid
versions/used markers/parameter packing hide only that slot; a damaged bank
payload falls back to its older valid A/B copy. Existing valid older record
versions use the platform's parameter-count migration and PHYS compatibility.

The app can create factory-derived FM6 sounds and retain their F1–F8 slot and
macros using the ordinary parameter record. It does not expose FM6 OWN/voice-bank
editing or create companion `up_fm6.c` records. External Felucca presets that need
custom OWN/voice-bank payloads are outside this sound editor's supported inputs.
Their companion sectors remain untouched.

`tools/fm1_install.py --backup/--restore` uses the existing ChordBoy archive and
bounded chunk protocol. IDs **2/3** carry the two complete, unchanged UPB1 payloads;
IDs 0/1 keep bank/session. Empty records mean no saved object and do not erase
a destination. The host validates sizes, bank headers and whole-transfer/archive
CRC before writes. Firmware validates bank layout, uses the same quiet guard,
and publishes the restored mirror without reboot. A corrupt individual record
is preserved by backup so healthy neighbours survive; browsing skips invalid
slots. The store has no per-record checksum, so a changed byte that remains a
legal value cannot be detected independently of the bank CRC.

CBS1 remains 360 bytes with its complete current sound/global arrays and CRC.
When sound parameter count is at most 111, reserved bytes 258–290 optionally
hold FX origin metadata: `FX` at 258–259, user slot 0..32 at 260, nine original
FX values as signed LE16 at 261–278 (type, A, B, C, mix, DIST, CHOR, DLY, REV),
and a twelve-byte zero-padded source name at 279–290. Byte 291 stays zero.
Older sessions without this tag load normally and derive their baseline from
the factory source; older readers ignore the reserved bytes. Arrays with more
than 111 parameters never use this optional metadata area. If the platform adds
parameters there, move this extension to a new explicit session schema before
claiming source/undo persistence for the larger array. `live_fx` is never saved.

No storage is taken from task 2453's chord-memory bank area
`0xA0000..0xBFFFF`, calibration, OTA staging, FM6 companions or loader sectors.

## Screen and verification handoff

Task 2448 can render `cb_screen_t` without reading live DSP: `fx_page`,
`fx_title`, four `fx_labels` / formatted `fx_values`, four raw values/min/max,
`sound_modified`, `user_slot`, proposed `fx_save_slot`, `fx_confirm` (0 none,
1 overwrite, 2 discard), `fx_prompt`, engine and starred preset name. Page IDs
are the six rows above, 0–5. Existing `fx[4]` remains the four raw send values.
No Felucca UI/editor module is composed; only its portable preset-format helpers
are included with the existing `UP_HOST` split.

`tools/chordboy_tests.sh` runs the native DSP FX harness, real NOR storage with
power cuts at every byte of a user-bank commit, all 32 slots, corrupt-slot
isolation, held-note/MIDI ownership, range/label checks, undo/discard,
overwrite/cancel, delayed-save/newer-edit behavior, session/backup round trips,
and headless WASM smoke. It emits `build/chordboy-fx-before-after.wav`, a one-second
stereo render with the same chord before and after an insert edit, and a temporary
plain-text FX screenshot. Device listening, physical encoder feel and CPU/stack
high-water measurement remain for the final install task.

## Pixel editor and browser (task 2448)

EDIT opens a focused attack/decay/sustain/release page, using the existing
Felucca envelope descriptors and parameters. K1–K4 edit the labelled values;
SAVE uses the same quiet user-patch save and overwrite confirmation as the FX
page. Changes keep held note ownership. The patch star also reflects envelope
edits, including clearing when the exact starting values are restored. EDIT on
the FX page continues to undo FX alone. The full Felucca application editor is
not composed into ChordBoy.

PRESETS and GLO+PRESETS show a five-row window derived from the same choices
that the loader uses; user records remain after factory presets in their engine.
The renderer consumes only the coherent screen snapshot. All six FX pages,
editor values, browser selections and confirmations use the ChordBoy pixel
font, palette and stepped gauges. Global FX stars follow session dirty state;
their footer explicitly calls for held SAVE of the session.
