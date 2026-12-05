# ChordBoy persistence and USB backups

The main loop uses Felucca `storage.c` without changing its flash format or
HAL. Every object has a 4 KiB A/B sector pair. Payload pages start at +256;
the 32-byte `FELU` commit header is written last, with sequence, length and
payload/header CRC32. Save verifies the written header and body. Interrupted
writes keep the prior valid copy; loading tries the older copy if the newest
header or payload is corrupt. The ChordBoy payloads have their own explicit
little-endian version, length, CRC and semantic validation.

| Object ID in ChordBoy backup | Payload | A / B flash offsets |
| --- | --- | --- |
| 0 | `CBKB` v1, 147-byte active pad bank | `0x97000` / `0x98000` (Felucca project 0) |
| 1 | `CBS1` v1, 360-byte saved session | `0x99000` / `0x9A000` (Felucca project 1) |
| 5 | `CBSQ` v1, 1,134-byte sequences | `0x9D000` / `0x9E000` (Felucca project 3) |
| 6 | `CBRT` v1, 28-byte MIDI routing matrix | `0xC0000` / `0xC1000` (Felucca object 26, unused user-sample area) |
| device calibration, excluded from portable backup | `CBC` v1, 32 bytes | `0xFC000` / `0xFD000` (Felucca settings) |

These tags prevent interpreting old Felucca projects/settings as ChordBoy
records. Missing/unknown/corrupt records leave the fresh major-triad bank and
app defaults in place; there is no attempt to read old app structures. Within
an intact bank record, each semantically invalid pad becomes fresh independently.
The pure core's strict bank decoder remains strict for importing/USB restore.
Calibration keeps the validated panel mapping in its own existing A/B record;
saving sessions cannot overwrite it. No on-device automatic migration from the
old firmware is attempted; use the host converter on data-only backups.

## Save and restore behavior

Actual changes to any of the 27 five-byte pad memories mark the bank dirty.
Selecting/playing a pad does not. Quiet bank autosave waits at least 1500 ms
since the latest actual edit, at least 1000 ms of quiet audio, and at least
2000 ms since the previous attempted flash transaction. It captures only the
bank. A main-loop gap over 250 ms restarts the quiet timer; all times use
unsigned subtraction across clock wrap. Failed saves retain dirty state and
back off through the same flash-gap guard.

SAVE held requests a whole-session save once. It waits for quiet/safe timing,
saves the bank first, then current settings and sound. `cb_platform_capture`
copies **all P_COUNT parameters, including part FX, even for an edited unsaved
patch**, the engine/preset choice and all G_COUNT globals. Compile-time capacity
checks prevent silently dropping future parameters. Mode, tempo, arp/strum
parameters, Bare Key, velocity, MIDI, Motion and other settings fields are saved.
Physical/latched ownership and animation phase are transient. Bank dirty is
cleared only if the successful committed snapshot still matches the live bank.
The bank and session are individually atomic records; a power cut between them
can keep the newer bank with the older session. This is intentional: bank
edits are independent of unsaved session edits.

GLO must precede SAVE. Hold both for **1000 ms**, independently of Hold Time,
to load the saved session and latest independent bank. Release does not save.
Restore crosses to the control boundary, panics owners and applies the records.
No saved session produces `NO SAVED SESSION`. A bank-only USB restore changes
only the bank; it does not load settings or a sound.

Guards cover physical and scheduled/latched owners (including silent NONE and
arp gaps), raw MIDI claims, live/releasing voices, measured audible mix tails,
An ISR audio-activity revision also catches brief sound between main-loop polls.
Guards include external transport playback, active USB audio recording, pending input and a USB
transfer lease. Update/rescue requests also block the target write. Immediately
before a write, the target backend locks and checks live input/MIDI/raw panel
latches again. A short transaction gate defers control/MIDI events until the
verified write ends; it never starts new playback between erase/program pages.
Felucca's RAM flash code, write-area checks, DMA silence, watchdog, LED blanking
and build audits are retained. This is host/static verification; hardware timing
and listening validation belongs to the final install task.

GLO tap opens Options. SELECT chooses Bare Key, Reset Key, Velocity, MIDI Out,
MIDI Channel, MIDI In (1–16/Omni), MIDI Clock (Internal/USB/TRS), Motion, Color Splash and About.
K1–K4 change the chosen value. Reset Key takes two OCT+ taps within two seconds,
on the same selected pad; it follows the normal bank autosave path. About has
K1 credit pages, version, licence families and the corresponding-source note;
full notices ship in CREDITS.md, LICENSING.md, LICENSE and LICENSES/.

## Payload layouts and future banks/patches

`CBKB` is the existing reusable core codec: bytes 0–3 magic, byte 4 version 1,
byte 5 zero, bytes 6–7 total size 147, then 27 entries of
`modifier_mask, signed_octave, spread, inversion, voicing`; trailing CRC32 over
the first 143 bytes. See `chord_core.h`. No selected-pad/session fields are
embedded, so each stored user slot can use the same exact 147-byte payload.

`CBS1` (360 bytes):

| Offset | Fields |
| --- | --- |
| 0–7 | `CBS1`, version 1, flags, LE16 size 360 (flags bit 0: Color Splash OFF; all other bits invalid; zero enables it) |
| 8–15 | bare_key, velocity, MIDI out channel (0–15), MIDI input channel (16=omni), MIDI output enabled, clock source, motion, USB rate preference |
| 16–19 | LE16 BPM, LE16 hold ms |
| 20–24 | mode, arp rate, pattern, gate %, octaves |
| 25–29 | LE16 strum interval, direction, human %, let ring |
| 30–35 | engine, preset, LE16 sound parameter count, LE16 global count |
| 36–291 | 128 signed LE16 current sound parameters; unused entries zero except optional FX-origin metadata (SOUND.md) |
| 292–355 | 32 signed LE16 globals; unused entries zero |
| 356–359 | LE32 CRC32 over bytes 0–355 |

The implemented bank/origin allocation is documented in [BANKS.md](BANKS.md):
origin ID 4 at 0x9B000/0x9C000, user bank IDs 16–31 at 0xA0000..0xBFFFF.
User patches use IDs 2/3 at 0xDC000..0xDFFFF, documented in SOUND.md.
The MIDI routing matrix uses ID 6: `CBRT`, version 1, LE16 size 28, then 8 ×
(channel 0–15, voice mask), then LE32 CRC32. It is written with the session on an
explicit SAVE hold and read at boot; a missing record starts from the PATCHBOY
layout. CBS1 is unchanged; session loads and USB session restores keep the
current matrix. Sequences use ID 5 at 0x9D000/0x9E000: `CBSQ`, version 1, LE16 size 1134, then
17 records of length (1–64), rate (0 = 1/4, 1 = 1/8, 2 = 1/16) and 64 step
bytes (key 0–26, 0xFE rest, 0xFF tie), then LE32 CRC32. Record 0 is the current
keys' sequence; records 1–16 follow user slots 01–16. Bank/slot/origin records
are unchanged, so fingerprints and factory payloads are unaffected. A missing or
invalid record leaves empty 16-step sequences. Sequences autosave with the bank
clock while playback is stopped; backups include ID 5 and tolerate firmware
that refuses it.
No user-sample storage writer is linked. These allocations cannot be reused by
one without changing the format/map. Calibration and update regions stay separate.

## Host tools (no device was contacted during development)

```sh
python3 tools/fm1_install.py --backup my-chordboy.json
python3 tools/fm1_install.py --restore my-chordboy.json --yes
python3 tools/convert_chordboy04_backup.py old.json converted.json
python3 tools/fm1_install.py --restore converted.json --yes
```

Backups use `format: chordboy-backup`, `version: 1`, firmware identity and an
`objects` list of `{id, size, crc, data}` (CRC32 and base64), with IDs 0/1, user-sound banks 2/3, origin 4 and user banks 16–31. See [SOUND.md](SOUND.md) for the
unchanged UPB1 records and optional CBS1 FX-origin metadata.
Current keys and origin are captured from RAM; the session exports its saved
record. Unsaved sessions are empty. Empty session/patch objects do not erase
existing destination records; user bank emptiness is an explicit tombstone
and clears that slot when restored.
The converter creates current keys plus MY 0.4 KEYS in user slot 01 and its
origin; restoring it preserves the new sound/session.
The CLI validates the entire file before sending a mutation, uses exclusive
creation for backups, and requires FM-1_938 rather than accepting loader/stock
identities. It does not retry COMMIT after a lost ACK. Release keys and allow at
least a second of quiet before restore. Busy commits fail without changing flash;
a lost commit ACK requires checking a new backup before deciding to retry.
Calibration is device-specific and stays on the device.

The supplied six legacy JSONs have an observed `CBK1` header, version 1,
144-byte length, 27 five-byte entries and a zero alignment byte. Object 23's
outer length/CRC is checked; unrelated legacy objects are never imported. The
converter uses the spec's shape order `octave,spread,inversion,voicing` after
the modifier byte and preserves signed octaves and all eight voicings. **The
observed real files cannot uniquely establish the shape field order**: the two
varying adjacent fields are only 0/1, and presumed octave/voicing fields are all
zero. The migration report and CLI explicitly report this uncertainty. An
explicit `--shape-order octave,inversion,spread,voicing` (or another complete
permutation) supports a future data-confirmed ordering. No old firmware code was
read. Host tests check all six real files and synthetic signed/extreme shapes.

## USB protocol

Uses Felucca's existing packed-7 SysEx frame and main-loop receiver, without
raw flash addresses: `00 59 CMD LEN24 BODY CHECKSUM`, checksum `~sum(BODY)`.
Request CMD `0x60`, response `0x61`. Replies start with
`status, object_id, total_len_LE16, offset_LE16`, followed by at most 24 bytes.
Status is cb_result_t: 0 OK, 1 invalid, 2 unavailable, 3 busy, 4 I/O failure.
No unsolicited stream and no per-byte interrupt work is added.

| Op | Request body |
| --- | --- |
| 0 GET | op, id, offset_LE16; offset zero captures that object |
| 1 BEGIN | op, id, length_LE16, whole_payload_CRC32_LE |
| 2 DATA | op, id, offset_LE16, 1–24 bytes; offsets must be contiguous |
| 3 COMMIT | op, id; requires complete data, CRC/schema/range checks and quiet guard |
| 4 END | op, id; release transfer lease |

Transfer state expires after ten seconds without a valid operation. A transfer
blocks autosave while leaving normal play responsive; only verified COMMIT can
write. Host and firmware tests cover malformed/truncated/out-of-order data,
wrong size/schema/CRC, playback busy, lease expiry, full sound/FX, CLI fake MIDI,
empty objects and corrupt backups. Tests run without opening MIDI hardware.
