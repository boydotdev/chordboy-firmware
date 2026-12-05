# ChordBoy preset banks

A bank is the complete **27 independent key memories**, encoded as the unchanged
147-byte bank payload v1. Sound, FX, tempo and motion settings are session data,
not part of a bank. The ten factory banks stay read-only in flash. Fresh installs
still start with the spec's 27 major triads; no factory bank is silently loaded.

`banks/factory.json` is the readable authority: every pad has its fixed root,
quality, octave, spread, inversion and voicing. `tools/gen_factory_banks.py`
generates the const payload/name tables; `--check` rejects drift in host tests, and the device build regenerates the
header directly from the source. `tools/check_factory_banks.py` runs the actual C codec and
chord builder and generates the tables below; `--check` rejects stale reports.
No hand-written pitch lists bypass the engine.

## Playing and managing the library

SEL hold opens BANKS; GLO first + SEQ is an alias. SELECT scrolls through ten factory entries, then USER 01–16.
PLAY loads the highlighted occupied bank. A load retains the previous keys and
origin in RAM; ARP undoes that last load once. Both reject held physical, latched
or let-ring owners with CB_BUSY; release them (or PANIC) and retry. Loads wait for
audio quiet before crossing the control boundary and use normal bank autosave.
They do not change sound, FX or motion. A new load replaces the one-level undo.

Select a user slot and hold SAVE to store the current keys there. An occupied
slot asks for a second separate SAVE hold within three seconds. REC tap asks for
a second REC tap within three seconds to clear an occupied user slot. Scrolling,
leaving BANKS, or timeout disarms the confirmation. Factory entries cannot be
stored or cleared. HOME returns to performance. SAVE outside BANKS and GLO+SAVE
keep their session meanings; GLO+FX and the FX-page SAVE gesture are untouched.
A failed write changes neither the directory nor the origin. No automatic retry
is performed after a flash failure.

The performance header shows the loaded/stored name and `*` when the actual key
contents differ from the origin's CRC fingerprint. Returning all controls to the
original values removes `*`, independently of autosave's dirty flag. Origin is
a name and content fingerprint, so overwriting or deleting its source slot does
not rename the keys. Storing selects the new USER name as origin. Session SAVE
stores the origin; unsaved origin changes follow the same restart/revert policy
as other unsaved session metadata. CUSTOM KEYS names fresh unnamed memories.
Undo is RAM-only and is invalidated by USB/current-session restore or restart.

Highlighted-bank audition is deliberately omitted: pads always play the current
keys. This preserves the established motion/latch/note-ownership rules. Load a
bank and use UNDO for a reversible audition.

`cb_screen_t` exposes `CB_VIEW_BANKS`, `bank_index` (0–25), `bank_factory`,
`bank_occupied`, `bank_name`, `bank_origin`, `bank_modified`, `bank_can_undo`,
`bank_confirm` (STORE=2/CLEAR=3), and `bank_pending`. The renderer consumes this
snapshot; it does not read flash or own notes. This is the drawing seam for task
2448. The initial text page also shows operation/confirmation messages.

## Musical choices

These are playable compact changes for practice, not claims to reproduce every
published arrangement or every passing chord of a copyrighted score. Repeated
phrases are retained in the demos. The supplied essential chord sets are all
present, with Gb7 replacing C7 in All the Things, and A7 replacing Eb7 in Round
Midnight as requested. Both Stella's Dm7b5 and Dm7 are available.

Arrivals keep their root in the actual pitches: G minor, Ab, D minor, C minor,
Bb, Eb minor, F and B. Drop 2/3 and modest spread open major/minor ninth colours.
Rootless A/B supply guide-tone ii–V shapes; Upper Struct is used only on actual
dominant-quality memories, where the b3 against major 3 is an intentional #9.
Passing chords take that tension; tonic chords retain clear identity. The
optimizer's choices were reviewed from the real-engine note tables, including
the low-interval limit and root retention on arrivals. Exotic names alone do
not establish that a chord works.

Two existing Quartal cases needed a musical correction. The web-compatible
minor stack previously started at b3: a Dm7 pad produced F–Bb–Eb–Ab–C, unrelated
to an unaccompanied D tonic. Minor Quartal now gives **D–G–C–F–A**, the rooted
So What stack (minor 11 colour). 9sus4 Quartal gives **D–G–C–E–A**, a rooted
Maiden Voyage sus9 colour. Other styles and the bank codec are unchanged. The
remaining 16,800 web golden cases still match exactly; 20,480 independent modal
Quartal/transform cases cover the intentional departure. Existing saved
Quartal minor/sus memories adopt this corrected sound.

So What anchors Dm7/Ebm7 with literal D3–G3–C4–F4–A4 and
Eb3–Ab3–Db4–Gb4–Bb4 stacks, without spread or inversion. E and A extras provide
D-Dorian quartal planing; the other diatonic pads offer seventh/ninth colours.
Chromatic physical roots provide side-slip/approach colours rather than stray
major triads. With fixed roots and this eight-style engine, not every chromatic
pad can spell a purely D-Dorian quartal stack; the complete note map makes those
approach colours explicit. Maiden Voyage uses four rooted sus9 quartal colours.
Its extra pads and So What's extras provide alternate drop/rootless/shell styles,
so every complete bank still has at least four styles.

## Flash and record layout

| Object | USB ID | Felucca record type | Sectors |
| --- | --- | --- | --- |
| Active keys (existing CBKB v1) | 0 | 1 | 0x97000 / 0x98000 |
| Session (existing CBS1 v1, 360 bytes) | 1 | 2 | 0x99000 / 0x9A000 |
| Saved origin (CBO1 v1, 36 bytes) | 4 | 3 | 0x9B000 / 0x9C000 |
| User banks 01–16 (CBUS v1, 176 bytes each) | 16–31 | 10–25 | 0xA0000..0xBFFFF, 8 KiB per A/B pair |

The two app-only hooks in Felucca `storage.c` extend its object count and address
map; its CRC, newest-valid-copy selection, commit-last writes and readback are
unchanged. Default Felucca builds retain their original count/map. No user-sample
writer/scanner is linked in ChordBoy; these sectors cannot later be shared with
user samples. Calibration remains at 0xFC000/0xFD000, user patches/FX at
0xDC000..0xDFFFF, loader/update regions and other platform allocations untouched.

All fields below are bytes or little-endian integers; no C struct is serialized.
CBUS: bytes 0–3 `CBUS`, 4 version=1, 5 occupied=0/1, 6–7 length=176, 8–24 printable
ASCII name (NUL-terminated, at most 16 characters), 25–171 a complete validated
CBKB v1 payload, 172–175 CRC32 of bytes 0–171. Empty records have an empty name
and a valid bank payload: a tombstone is committed to one A/B copy, preserving
power-cut recovery. A foreign, malformed or corrupt slot is independently empty;
it never prevents another slot from loading. Each slot has its own A/B pair.

CBO1: bytes 0–3 `CBO1`, 4 version=1, 5 reserved=0, 6–7 length=36, 8–24 name,
25–27 zero padding, 28–31 origin-bank fingerprint (CBKB's CRC32), 32–35 record
CRC32 of bytes 0–31. An unavailable origin falls back to CUSTOM KEYS. An ordinary
quiet bank autosave does not save origin/session metadata. An explicit session
SAVE writes keys, session and origin as three separately recoverable A/B objects;
as before, this is not a cross-object atomic transaction.

## USB backup and restoring 0.4 keys

The existing `fm1_install.py --backup FILE` / `--restore FILE --yes` framing and
JSON `chordboy-backup` version 1 now include USB objects 4 and 16–31, alongside user-patch objects 2/3. Current keys
are captured from RAM, including edits not yet quiet-saved. The origin is also
captured from RAM. Session object 1 retains the existing saved-session behavior.
Empty/corrupt user slots are exported as validated tombstones, so restoring a
full archive also clears destination slots that were empty in the archive.
An older archive with no slot objects leaves those destination slots alone.
Every supplied object is validated before any host-side restore writes begin.

Each object uses the existing bounded 24-byte transfer chunks, 10-second lease,
quiet/held/queue guards, CRC checks and commit-without-retry policy. Restoring a
slot updates only that directory entry; restoring keys invalidates RAM undo.
Restore keys, then session, then user patches, origin, and bank slots. The origin object follows
session and user-patch objects so the restored header is paired with the intended original fingerprint.
Close ends the lease; failed COMMIT is never retried automatically.

`tools/convert_chordboy04_backup.py` now puts the converted 27 keys both in current
keys object 0 and user object 16 named **MY 0.4 KEYS**, with matching origin
object 4. It still imports no old
sounds/session and still reports the legacy shape-order uncertainty described in
PERSISTENCE.md. The attached converted latest 0.4.3 backup is the restorable
handoff for task 2450. No FM-1 is contacted by generation, testing or rendering.

## Demo reproduction

`python3 tools/render_bank_demos.py` compiles the native Felucca/ChordBoy host
composition, uses default ANALOG / SOFT PAD at velocity 100, and plays the exact
source `changes` at 90 BPM / two beats per chord. It renders ten separate WAVs
and joins them in source order with a short separator. The shared DSP runs at
44.1 kHz; the joined delivery is mono PCM16 at the native 44.1 kHz to stay below 25 MiB.
No substitute oscillator or external synthesizer is used. Notes are gated for
1.1 seconds with the remaining beat time for the default release. Timings and
signal statistics are written beside the audio. The supplied demo is a listening
proxy; device speakers/output, CPU load and live playing still require hardware
validation by the final install task.

<!-- generated real-engine note tables -->

## Register and voice-leading report

MIDI limits apply to **all 270 pads**, including extras. No note is below D3 (50) or above D6 (86); no adjacent 1–2-semitone interval starts below G3 (55). Values below are measured from `cb_chord_build`, not inferred from the style label. Four or more styles appear in each bank.

Top motion is the absolute change of the highest sounding note between adjacent demo changes. Mean pitch motion is the average of the two directional mean distances to the nearest note in the next/previous chord, in semitones. It measures parsimonious pitch movement, not a promised assignment of independent legato voices. Common tones are exact MIDI matches. Repeated chords count as zero motion.

| Bank | Full pad range (MIDI) | Styles | Largest top leap | Mean top motion | Mean pitch motion | Mean common tones |
| --- | --- | --- | --- | --- | --- | --- |
| AUTUMN LEAVES | 54–83 | 7 | 2 | 0.93 | 1.13 | 1.60 |
| ALL THE THINGS | 53–80 | 8 | 3 | 1.03 | 1.03 | 1.38 |
| BLUE IN GREEN | 55–83 | 6 | 2 | 0.78 | 1.27 | 1.22 |
| MAIDEN VOYAGE | 54–83 | 7 | 2 | 0.31 | 0.46 | 3.46 |
| SO WHAT | 50–82 | 6 | 1 | 0.29 | 0.29 | 3.57 |
| SOLAR | 54–81 | 8 | 2 | 0.71 | 0.99 | 1.86 |
| STELLA | 54–81 | 8 | 5 | 1.23 | 1.59 | 1.09 |
| ROUND MIDNIGHT | 58–79 | 7 | 1 | 0.44 | 1.11 | 1.56 |
| GIRL IPANEMA | 54–81 | 7 | 2 | 0.57 | 0.82 | 2.11 |
| GIANT STEPS | 55–80 | 8 | 2 | 0.77 | 1.13 | 1.04 |

## Pad maps and actual notes

Pad IDs are zero-based. Root labels are fixed physical F3..G5; octave is a relative knob offset. Flats are used for readable jazz spelling (Gb is the physical F# pad). “Chord” is the requested quality; Quartal and Upper Struct deliberately colour its literal pitch set. Read the actual notes when choosing a colour. Repeated-root pads are independent voicings.

### AUTUMN LEAVES — G minor

Demo changes (pad IDs, repeated phrases retained): 7, 0, 5, 10, 4, 9, 2, 14, 7, 0, 5, 10, 4, 9, 14, 2.

Chord sequence: Cm7 → F7 → Bbmaj7 → Ebmaj7 → Am7b5 → D7 → Gm7 → Gm9 → Cm7 → F7 → Bbmaj7 → Ebmaj7 → Am7b5 → D7 → Gm9 → Gm7.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | F7 | Rootless B | 1 / 1 / +0 | C4 Eb4 A4 G5 | changes |
| 1 / Gb3 | Gbdim7 | Drop 2 | 1 / 3 / +0 | C4 A4 Eb5 Gb5 | extra |
| 2 / G3 | Gm7 | Drop 2 | 1 / 1 / +0 | Bb3 D4 G4 F5 | changes |
| 3 / Ab3 | Abmaj7 | Drop 3 | 0 / 0 / +1 | C4 Ab4 Eb5 G5 | extra |
| 4 / A3 | Am7b5 | Drop 3 | 0 / 0 / +1 | C4 A4 Eb5 G5 | changes |
| 5 / Bb3 | Bbmaj7 | Drop 3 | 0 / 3 / +0 | D4 A4 Bb4 F5 | changes |
| 6 / B3 | Bm7b5 | Rootless A | 0 / 1 / +0 | D4 F4 A4 D5 | extra |
| 7 / C4 | Cm7 | Rootless B | 1 / 0 / +0 | Bb3 Eb4 Eb5 G5 | changes |
| 8 / Db4 | Db7 | Rootless B | 1 / 3 / -1 | B3 Ab4 Eb5 F5 | extra |
| 9 / D4 | D7 | Rootless B | 1 / 3 / -1 | C4 A4 E5 Gb5 | changes |
| 10 / Eb4 | Ebmaj7 | Close | 1 / 3 / -1 | Eb4 Bb4 D5 G5 | changes |
| 11 / E4 | Em7b5 | Shell | 0 / 0 / +0 | E4 G4 D5 | extra |
| 12 / F4 | F7 | Quartal | 1 / 1 / -2 | Db4 Eb4 Ab4 Gb5 | extra |
| 13 / Gb4 | Gbdim7 | Drop 2 | 1 / 3 / -1 | C4 A4 Eb5 Gb5 | extra |
| 14 / G4 | Gm9 | Drop 3 | 1 / 1 / -1 | Bb3 D4 G4 A4 F5 | changes |
| 15 / Ab4 | Abmaj7 | Drop 3 | 0 / 0 / +0 | C4 Ab4 Eb5 G5 | extra |
| 16 / A4 | Am7b5 | Rootless A | 1 / 0 / -1 | C4 Eb4 C5 G5 | extra |
| 17 / Bb4 | Bbmaj7 | Rootless B | 1 / 3 / -2 | A3 F4 C5 D5 | extra |
| 18 / B4 | Bm7b5 | Shell | 1 / 0 / -1 | B3 A4 D5 | extra |
| 19 / C5 | Cm7 | Quartal | 0 / 0 / -1 | C4 F4 Bb4 Eb5 G5 | extra |
| 20 / Db5 | Db7 | Drop 2 | 1 / 0 / -1 | Ab3 F4 Db5 B5 | extra |
| 21 / D5 | D7 | Drop 3 | 1 / 3 / -2 | Gb3 A4 C5 D5 | extra |
| 22 / Eb5 | Ebmaj7 | Rootless A | 1 / 0 / -2 | G3 D4 Bb4 F5 | extra |
| 23 / E5 | Em7b5 | Rootless B | 1 / 3 / -2 | D4 G4 Bb4 G5 | extra |
| 24 / F5 | F7 | Shell | 0 / 0 / -1 | F4 A4 Eb5 | extra |
| 25 / Gb5 | Gbdim7 | Drop 2 | 1 / 3 / -2 | C4 A4 Eb5 Gb5 | extra |
| 26 / G5 | Gm7 | Drop 2 | 1 / 1 / -2 | Bb3 D4 G4 F5 | extra |

### ALL THE THINGS — Ab major

Demo changes (pad IDs, repeated phrases retained): 0, 5, 10, 3, 8, 2, 7, 19, 0, 17, 22, 3, 4, 9, 14, 1, 6, 11, 13, 0, 5, 10, 3, 8, 20, 19, 18, 5, 10, 3.

Chord sequence: Fm7 → Bbm7 → Eb7 → Abmaj7 → Dbmaj7 → G7 → Cmaj7 → Cm7 → Fm7 → Bb7 → Ebmaj7 → Abmaj7 → Am7 → D7 → Gmaj7 → Gbm7b5 → B7 → Emaj7 → Gb7 → Fm7 → Bbm7 → Eb7 → Abmaj7 → Dbmaj7 → Dbm7 → Cm7 → Bdim7 → Bbm7 → Eb7 → Abmaj7.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | Fm7 | Drop 2 | 1 / 3 / +0 | C4 Ab4 Eb5 F5 | changes |
| 1 / Gb3 | Gbm7b5 | Drop 3 | 0 / 0 / +1 | A3 Gb4 C5 E5 | changes |
| 2 / G3 | G7 | Upper Struct | 1 / 1 / +0 | D4 F4 Bb4 B4 F5 | changes |
| 3 / Ab3 | Abmaj7 | Drop 3 | 0 / 3 / +0 | C4 G4 Ab4 Eb5 | changes |
| 4 / A3 | Am7 | Drop 3 | 0 / 3 / +0 | C4 G4 A4 E5 | changes |
| 5 / Bb3 | Bbm7 | Drop 3 | 0 / 3 / +0 | Db4 Ab4 Bb4 F5 | changes |
| 6 / B3 | B7 | Rootless B | 1 / 3 / -1 | A3 Gb4 Db5 Eb5 | changes |
| 7 / C4 | Cmaj7 | Drop 3 | 0 / 3 / +0 | E4 B4 C5 G5 | changes |
| 8 / Db4 | Dbmaj7 | Close | 1 / 3 / -1 | Db4 Ab4 C5 F5 | changes |
| 9 / D4 | D7 | Rootless B | 0 / 0 / +0 | C4 Gb4 A4 E5 | changes |
| 10 / Eb4 | Eb7 | Rootless B | 0 / 0 / +0 | Db4 G4 Bb4 F5 | changes |
| 11 / E4 | Emaj7 | Drop 3 | 0 / 0 / +0 | Ab3 E4 B4 Eb5 | changes |
| 12 / F4 | Fm7 | Drop 2 | 1 / 3 / -1 | C4 Ab4 Eb5 F5 | extra |
| 13 / Gb4 | Gb7 | Upper Struct | 1 / 0 / -1 | A3 Db4 E4 Bb4 E5 | changes |
| 14 / G4 | Gmaj7 | Drop 3 | 0 / 3 / -1 | B3 Gb4 G4 D5 | changes |
| 15 / Ab4 | Abmaj7 | Drop 3 | 0 / 0 / +0 | C4 Ab4 Eb5 G5 | extra |
| 16 / A4 | Am7 | Rootless A | 1 / 0 / -1 | C4 E4 C5 G5 | extra |
| 17 / Bb4 | Bb7 | Rootless A | 1 / 3 / -2 | D4 Ab4 C5 F5 | changes |
| 18 / B4 | Bdim7 | Drop 3 | 0 / 3 / -1 | D4 Ab4 B4 F5 | changes |
| 19 / C5 | Cm7 | Rootless B | 1 / 1 / -1 | Eb4 Bb4 Eb5 G5 | changes |
| 20 / Db5 | Dbm7 | Rootless A | 0 / 1 / -1 | E4 Ab4 B4 E5 | changes |
| 21 / D5 | D7 | Rootless B | 0 / 0 / -1 | C4 Gb4 A4 E5 | extra |
| 22 / Eb5 | Ebmaj7 | Drop 2 | 1 / 3 / -2 | Bb3 G4 D5 Eb5 | changes |
| 23 / E5 | Emaj7 | Shell | 0 / 0 / -1 | E4 Ab4 Eb5 | extra |
| 24 / F5 | Fm7 | Quartal | 1 / 0 / -2 | F3 Eb4 Bb4 C5 Ab5 | extra |
| 25 / Gb5 | Gbm7b5 | Drop 2 | 0 / 0 / -1 | C4 Gb4 A4 E5 | extra |
| 26 / G5 | G7 | Drop 3 | 0 / 0 / -1 | B3 G4 D5 F5 | extra |

### BLUE IN GREEN — D minor

Demo changes (pad IDs, repeated phrases retained): 5, 4, 9, 8, 7, 0, 5, 11, 16, 21.

Chord sequence: Bbmaj7 → A7 → Dm7 → Db7 → Cm7 → F7 → Bbmaj7 → E7 → Am7 → Dm9.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | F7 | Rootless B | 1 / 1 / +0 | C4 Eb4 A4 G5 | changes |
| 1 / Gb3 | Gbm7b5 | Drop 2 | 0 / 0 / +1 | C4 Gb4 A4 E5 | extra |
| 2 / G3 | Gmaj9 | Drop 3 | 1 / 1 / +0 | B3 D4 G4 A4 Gb5 | extra |
| 3 / Ab3 | Ab7 | Rootless A | 1 / 3 / -1 | C4 Gb4 Bb4 Eb5 | extra |
| 4 / A3 | A7 | Rootless A | 1 / 3 / -1 | Db4 G4 B4 E5 | changes |
| 5 / Bb3 | Bbmaj7 | Drop 3 | 0 / 3 / +0 | D4 A4 Bb4 F5 | changes |
| 6 / B3 | Bm7b5 | Rootless B | 1 / 0 / +0 | A3 D4 D5 F5 | extra |
| 7 / C4 | Cm7 | Rootless B | 1 / 0 / +0 | Bb3 Eb4 Eb5 G5 | changes |
| 8 / Db4 | Db7 | Rootless B | 1 / 3 / -1 | B3 Ab4 Eb5 F5 | changes |
| 9 / D4 | Dm7 | Rootless B | 1 / 3 / -1 | C4 F4 A4 F5 | changes |
| 10 / Eb4 | Ebmaj7 | Shell | 0 / 0 / +0 | Eb4 G4 D5 | extra |
| 11 / E4 | E7 | Quartal | 0 / 0 / -1 | D4 G4 C5 F5 | changes |
| 12 / F4 | F7 | Quartal | 1 / 1 / -2 | Db4 Eb4 Ab4 Gb5 | extra |
| 13 / Gb4 | Gbm7b5 | Drop 2 | 0 / 0 / +0 | C4 Gb4 A4 E5 | extra |
| 14 / G4 | Gmaj9 | Drop 3 | 1 / 1 / -1 | B3 D4 G4 A4 Gb5 | extra |
| 15 / Ab4 | Ab7 | Rootless A | 1 / 3 / -2 | C4 Gb4 Bb4 Eb5 | extra |
| 16 / A4 | Am7 | Rootless B | 1 / 1 / -1 | C4 G4 C5 E5 | changes |
| 17 / Bb4 | Bbmaj7 | Rootless B | 1 / 3 / -2 | A3 F4 C5 D5 | extra |
| 18 / B4 | Bm7b5 | Shell | 1 / 0 / -1 | B3 A4 D5 | extra |
| 19 / C5 | Cm7 | Quartal | 0 / 0 / -1 | C4 F4 Bb4 Eb5 G5 | extra |
| 20 / Db5 | Db7 | Drop 2 | 1 / 0 / -1 | Ab3 F4 Db5 B5 | extra |
| 21 / D5 | Dm9 | Drop 2 | 1 / 4 / -2 | C4 F4 A4 D5 E5 | changes |
| 22 / Eb5 | Ebmaj7 | Drop 3 | 1 / 3 / -2 | G3 Bb4 D5 Eb5 | extra |
| 23 / E5 | E7 | Rootless A | 1 / 0 / -2 | Ab3 D4 B4 Gb5 | extra |
| 24 / F5 | F7 | Rootless B | 1 / 1 / -2 | C4 Eb4 A4 G5 | extra |
| 25 / Gb5 | Gbm7b5 | Shell | 0 / 0 / -1 | Gb4 A4 E5 | extra |
| 26 / G5 | Gmaj9 | Drop 2 | 1 / 1 / -2 | B3 Gb4 G4 A4 D5 | extra |

### MAIDEN VOYAGE — D modal

Demo changes (pad IDs, repeated phrases retained): 9, 9, 0, 0, 9, 9, 0, 0, 10, 10, 8, 8, 9, 9.

Chord sequence: D9sus4 → D9sus4 → F9sus4 → F9sus4 → D9sus4 → D9sus4 → F9sus4 → F9sus4 → Eb9sus4 → Eb9sus4 → Db9sus4 → Db9sus4 → D9sus4 → D9sus4.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | F9sus4 | Quartal | 1 / 1 / +0 | Eb4 F4 Bb4 C5 G5 | changes |
| 1 / Gb3 | Gbm7b5 | Drop 2 | 0 / 0 / +1 | C4 Gb4 A4 E5 | extra |
| 2 / G3 | Gmaj9 | Drop 3 | 1 / 1 / +0 | B3 D4 G4 A4 Gb5 | extra |
| 3 / Ab3 | Ab7 | Rootless A | 1 / 3 / -1 | C4 Gb4 Bb4 Eb5 | extra |
| 4 / A3 | Am9 | Rootless B | 1 / 0 / +0 | G3 E4 C5 B5 | extra |
| 5 / Bb3 | Bbmaj7 | Shell | 1 / 0 / +0 | Bb3 A4 D5 | extra |
| 6 / B3 | Bm7b5 | Drop 2 | 1 / 1 / +0 | D4 F4 B4 A5 | extra |
| 7 / C4 | C7 | Drop 2 | 1 / 0 / +0 | G3 E4 C5 Bb5 | extra |
| 8 / Db4 | Db9sus4 | Quartal | 1 / 3 / -1 | Db4 Ab4 B4 Eb5 Gb5 | changes |
| 9 / D4 | D9sus4 | Quartal | 1 / 3 / -1 | D4 A4 C5 E5 G5 | changes |
| 10 / Eb4 | Eb9sus4 | Quartal | 1 / 1 / -1 | Db4 Eb4 Ab4 Bb4 F5 | changes |
| 11 / E4 | Em7 | Drop 3 | 1 / 3 / -1 | G3 B4 D5 E5 | extra |
| 12 / F4 | F9sus4 | Rootless A | 1 / 0 / -1 | C4 G4 Eb5 | extra |
| 13 / Gb4 | Gbm7b5 | Rootless B | 1 / 1 / -1 | A3 E4 A4 C5 | extra |
| 14 / G4 | Gmaj9 | Shell | 0 / 0 / +0 | G4 B4 Gb5 | extra |
| 15 / Ab4 | Ab7 | Quartal | 1 / 0 / -2 | Gb3 E4 B4 A5 | extra |
| 16 / A4 | Am9 | Drop 2 | 1 / 1 / -1 | C4 G4 A4 B4 E5 | extra |
| 17 / Bb4 | Bbmaj7 | Drop 3 | 0 / 3 / -1 | D4 A4 Bb4 F5 | extra |
| 18 / B4 | Bm7b5 | Rootless A | 0 / 1 / -1 | D4 F4 A4 D5 | extra |
| 19 / C5 | C7 | Rootless B | 1 / 3 / -2 | Bb3 G4 D5 E5 | extra |
| 20 / Db5 | Db9sus4 | Close | 1 / 4 / -2 | Db4 Ab4 B4 Eb5 Gb5 | extra |
| 21 / D5 | D9sus4 | Quartal | 0 / 4 / -2 | D4 G4 A4 C5 E5 | extra |
| 22 / Eb5 | Eb9sus4 | Drop 2 | 0 / 0 / -1 | Db4 Eb4 Ab4 Bb4 F5 | extra |
| 23 / E5 | Em7 | Drop 3 | 1 / 3 / -2 | G3 B4 D5 E5 | extra |
| 24 / F5 | F9sus4 | Rootless A | 1 / 0 / -2 | C4 G4 Eb5 | extra |
| 25 / Gb5 | Gbm7b5 | Rootless B | 1 / 1 / -2 | A3 E4 A4 C5 | extra |
| 26 / G5 | Gmaj9 | Shell | 0 / 0 / -1 | G4 B4 Gb5 | extra |

### SO WHAT — D Dorian

Demo changes (pad IDs, repeated phrases retained): 9, 9, 9, 9, 10, 10, 9, 9.

Chord sequence: Dm7 → Dm7 → Dm7 → Dm7 → Ebm7 → Ebm7 → Dm7 → Dm7.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | Fmaj9 | Drop 2 | 0 / 0 / +1 | E4 F4 A4 C5 G5 | extra |
| 1 / Gb3 | Gb7 | Drop 3 | 0 / 0 / +1 | Bb3 Gb4 Db5 E5 | extra |
| 2 / G3 | G9 | Rootless A | 1 / 0 / +0 | B3 F4 D5 A5 | extra |
| 3 / Ab3 | Ab7 | Rootless B | 1 / 0 / +0 | Gb3 Eb4 C5 Bb5 | extra |
| 4 / A3 | Am9 | Quartal | 0 / 0 / +0 | A3 D4 G4 C5 E5 | extra |
| 5 / Bb3 | Bbmaj7 | Drop 2 | 1 / 1 / +0 | D4 F4 Bb4 A5 | extra |
| 6 / B3 | Bm7b5 | Drop 3 | 0 / 3 / +0 | D4 A4 B4 F5 | extra |
| 7 / C4 | Cmaj7 | Rootless A | 1 / 1 / -1 | B3 E4 G4 D5 | extra |
| 8 / Db4 | Db7 | Rootless B | 1 / 3 / -1 | B3 Ab4 Eb5 F5 | extra |
| 9 / D4 | Dm7 | Quartal | 0 / 0 / -1 | D3 G3 C4 F4 A4 | changes |
| 10 / Eb4 | Ebm7 | Quartal | 0 / 0 / -1 | Eb3 Ab3 Db4 Gb4 Bb4 | changes |
| 11 / E4 | Em7 | Quartal | 0 / 0 / -1 | E3 A3 D4 G4 B4 | extra |
| 12 / F4 | Fmaj9 | Drop 2 | 0 / 0 / +0 | E4 F4 A4 C5 G5 | extra |
| 13 / Gb4 | Gb7 | Drop 3 | 0 / 0 / +0 | Bb3 Gb4 Db5 E5 | extra |
| 14 / G4 | G9 | Rootless A | 1 / 0 / -1 | B3 F4 D5 A5 | extra |
| 15 / Ab4 | Ab7 | Rootless B | 1 / 0 / -1 | Gb3 Eb4 C5 Bb5 | extra |
| 16 / A4 | Am9 | Quartal | 0 / 0 / -1 | A3 D4 G4 C5 E5 | extra |
| 17 / Bb4 | Bbmaj7 | Drop 2 | 1 / 1 / -1 | D4 F4 Bb4 A5 | extra |
| 18 / B4 | Bm7b5 | Drop 3 | 0 / 3 / -1 | D4 A4 B4 F5 | extra |
| 19 / C5 | Cmaj7 | Rootless A | 1 / 1 / -2 | B3 E4 G4 D5 | extra |
| 20 / Db5 | Db7 | Rootless B | 1 / 3 / -2 | B3 Ab4 Eb5 F5 | extra |
| 21 / D5 | Dm9 | Quartal | 0 / 0 / -1 | D4 G4 C5 F5 A5 | extra |
| 22 / Eb5 | Ebm9 | Drop 2 | 0 / 0 / -1 | Db4 Eb4 Gb4 Bb4 F5 | extra |
| 23 / E5 | Em7 | Quartal | 0 / 0 / -2 | E3 A3 D4 G4 B4 | extra |
| 24 / F5 | Fmaj9 | Rootless A | 1 / 0 / -2 | A3 E4 C5 G5 | extra |
| 25 / Gb5 | Gb7 | Rootless B | 1 / 1 / -2 | Db4 E4 Bb4 Ab5 | extra |
| 26 / G5 | G9 | Shell | 0 / 0 / -1 | G4 B4 F5 | extra |

### SOLAR — C minor

Demo changes (pad IDs, repeated phrases retained): 7, 7, 2, 19, 0, 0, 12, 5, 10, 22, 3, 8, 9, 14, 7.

Chord sequence: Cm(maj7) → Cm(maj7) → Gm7 → C7 → Fmaj7 → Fmaj7 → Fm7 → Bb7 → Ebmaj7 → Ebm7 → Ab7 → Dbmaj7 → Dm7b5 → G7 → Cm(maj7).

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | Fmaj7 | Drop 2 | 1 / 3 / +0 | C4 A4 E5 F5 | changes |
| 1 / Gb3 | Gb7 | Drop 2 | 0 / 0 / +1 | Db4 Gb4 Bb4 E5 | extra |
| 2 / G3 | Gm7 | Drop 3 | 0 / 0 / +1 | Bb3 G4 D5 F5 | changes |
| 3 / Ab3 | Ab7 | Upper Struct | 1 / 1 / +0 | Eb4 Gb4 B4 C5 Gb5 | changes |
| 4 / A3 | Am7b5 | Drop 3 | 0 / 0 / +1 | C4 A4 Eb5 G5 | extra |
| 5 / Bb3 | Bb7 | Rootless A | 1 / 3 / -1 | D4 Ab4 C5 F5 | changes |
| 6 / B3 | Bdim7 | Rootless A | 1 / 0 / +0 | D4 F4 D5 Ab5 | extra |
| 7 / C4 | Cm(maj7) | Close | 1 / 3 / -1 | C4 G4 B4 Eb5 | changes |
| 8 / Db4 | Dbmaj7 | Close | 1 / 3 / -1 | Db4 Ab4 C5 F5 | changes |
| 9 / D4 | Dm7b5 | Rootless B | 1 / 3 / -1 | C4 F4 Ab4 F5 | changes |
| 10 / Eb4 | Ebmaj7 | Close | 1 / 3 / -1 | Eb4 Bb4 D5 G5 | changes |
| 11 / E4 | Em7b5 | Rootless B | 1 / 3 / -1 | D4 G4 Bb4 G5 | extra |
| 12 / F4 | Fm7 | Drop 2 | 1 / 3 / -1 | C4 Ab4 Eb5 F5 | changes |
| 13 / Gb4 | Gb7 | Shell | 0 / 0 / +0 | Gb4 Bb4 E5 | extra |
| 14 / G4 | G7 | Upper Struct | 1 / 1 / -1 | D4 F4 Bb4 B4 F5 | changes |
| 15 / Ab4 | Ab7 | Quartal | 1 / 0 / -2 | Gb3 E4 B4 A5 | extra |
| 16 / A4 | Am7b5 | Drop 2 | 1 / 1 / -1 | C4 Eb4 A4 G5 | extra |
| 17 / Bb4 | Bb7 | Drop 3 | 0 / 3 / -1 | D4 Ab4 Bb4 F5 | extra |
| 18 / B4 | Bdim7 | Rootless A | 1 / 0 / -1 | D4 F4 D5 Ab5 | extra |
| 19 / C5 | C7 | Rootless B | 1 / 3 / -2 | Bb3 G4 D5 E5 | changes |
| 20 / Db5 | Dbmaj7 | Rootless B | 1 / 3 / -2 | C4 Ab4 Eb5 F5 | extra |
| 21 / D5 | Dm7b5 | Shell | 1 / 0 / -1 | D4 C5 F5 | extra |
| 22 / Eb5 | Ebm7 | Rootless B | 1 / 3 / -2 | Db4 Gb4 Bb4 Gb5 | changes |
| 23 / E5 | Em7b5 | Drop 2 | 1 / 3 / -2 | Bb3 G4 D5 E5 | extra |
| 24 / F5 | Fmaj7 | Drop 2 | 0 / 0 / -1 | C4 F4 A4 E5 | extra |
| 25 / Gb5 | Gb7 | Drop 3 | 0 / 0 / -1 | Bb3 Gb4 Db5 E5 | extra |
| 26 / G5 | Gm7 | Rootless A | 1 / 0 / -2 | Bb3 D4 Bb4 F5 | extra |

### STELLA — Bb major

Demo changes (pad IDs, repeated phrases retained): 11, 4, 7, 0, 12, 5, 10, 3, 17, 11, 4, 9, 2, 19, 0, 17, 3, 17, 21, 2, 7, 0, 17.

Chord sequence: Em7b5 → A7 → Cm7 → F7 → Fm7 → Bb7 → Ebmaj7 → Ab7 → Bbmaj7 → Em7b5 → A7 → Dm7b5 → G7 → Cm7b5 → F7 → Bbmaj7 → Ab7 → Bbmaj7 → Dm7 → G7 → Cm7 → F7 → Bbmaj7.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | F7 | Rootless A | 1 / 0 / +0 | A3 Eb4 C5 G5 | changes |
| 1 / Gb3 | Gbmaj7 | Drop 2 | 0 / 0 / +1 | Db4 Gb4 Bb4 F5 | extra |
| 2 / G3 | G7 | Upper Struct | 1 / 0 / +0 | Bb3 D4 F4 B4 F5 | changes |
| 3 / Ab3 | Ab7 | Quartal | 1 / 1 / -1 | E4 Gb4 B4 A5 | changes |
| 4 / A3 | A7 | Rootless A | 1 / 3 / -1 | Db4 G4 B4 E5 | changes |
| 5 / Bb3 | Bb7 | Rootless A | 1 / 3 / -1 | D4 Ab4 C5 F5 | changes |
| 6 / B3 | Bmaj7 | Drop 3 | 0 / 3 / +0 | Eb4 Bb4 B4 Gb5 | extra |
| 7 / C4 | Cm7 | Rootless B | 1 / 0 / +0 | Bb3 Eb4 Eb5 G5 | changes |
| 8 / Db4 | Db7 | Rootless A | 1 / 1 / -1 | B3 F4 Ab4 Eb5 | extra |
| 9 / D4 | Dm7b5 | Rootless B | 1 / 3 / -1 | C4 F4 Ab4 F5 | changes |
| 10 / Eb4 | Ebmaj7 | Close | 1 / 3 / -1 | Eb4 Bb4 D5 G5 | changes |
| 11 / E4 | Em7b5 | Drop 2 | 1 / 3 / -1 | Bb3 G4 D5 E5 | changes |
| 12 / F4 | Fm7 | Drop 2 | 1 / 3 / -1 | C4 Ab4 Eb5 F5 | changes |
| 13 / Gb4 | Gbmaj7 | Rootless B | 1 / 1 / -1 | Db4 F4 Bb4 Ab5 | extra |
| 14 / G4 | G7 | Shell | 0 / 0 / +0 | G4 B4 F5 | extra |
| 15 / Ab4 | Ab7 | Quartal | 1 / 0 / -2 | Gb3 E4 B4 A5 | extra |
| 16 / A4 | A7 | Drop 2 | 1 / 1 / -1 | Db4 E4 A4 G5 | extra |
| 17 / Bb4 | Bbmaj7 | Close | 1 / 0 / -1 | Bb3 F4 D5 A5 | changes |
| 18 / B4 | Bmaj7 | Drop 3 | 0 / 3 / -1 | Eb4 Bb4 B4 Gb5 | extra |
| 19 / C5 | Cm7b5 | Rootless B | 1 / 0 / -1 | Bb3 Eb4 Eb5 Gb5 | changes |
| 20 / Db5 | Db7 | Rootless A | 1 / 1 / -2 | B3 F4 Ab4 Eb5 | extra |
| 21 / D5 | Dm7 | Rootless B | 1 / 0 / -1 | C4 F4 F5 A5 | changes |
| 22 / Eb5 | Ebmaj7 | Rootless B | 1 / 1 / -2 | Bb3 D4 G4 F5 | extra |
| 23 / E5 | Em7b5 | Shell | 0 / 0 / -1 | E4 G4 D5 | extra |
| 24 / F5 | F7 | Quartal | 1 / 1 / -3 | Db4 Eb4 Ab4 Gb5 | extra |
| 25 / Gb5 | Gbmaj7 | Drop 2 | 0 / 0 / -1 | Db4 Gb4 Bb4 F5 | extra |
| 26 / G5 | G7 | Drop 3 | 0 / 0 / -1 | B3 G4 D5 F5 | extra |

### ROUND MIDNIGHT — Eb minor

Demo changes (pad IDs, repeated phrases retained): 10, 22, 0, 5, 22, 3, 8, 6, 7, 12, 17, 18, 6, 4, 3, 15, 0, 5, 22.

Chord sequence: Ebm(maj9) → Ebm9 → Fm7b5 → Bb7 → Ebm9 → Abm7 → Db7 → Bmaj7 → Cm7b5 → F7 → Bbm7 → B7 → Bmaj7 → A7 → Abm7 → Ab7 → Fm7b5 → Bb7 → Ebm9.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | Fm7b5 | Drop 2 | 1 / 3 / +0 | B3 Ab4 Eb5 F5 | changes |
| 1 / Gb3 | Gb7 | Drop 2 | 0 / 0 / +1 | Db4 Gb4 Bb4 E5 | extra |
| 2 / G3 | Gm7b5 | Drop 3 | 0 / 0 / +1 | Bb3 G4 Db5 F5 | extra |
| 3 / Ab3 | Abm7 | Rootless A | 1 / 0 / +0 | B3 Eb4 B4 Gb5 | changes |
| 4 / A3 | A7 | Upper Struct | 1 / 0 / +0 | C4 E4 G4 Db5 G5 | changes |
| 5 / Bb3 | Bb7 | Rootless A | 1 / 3 / -1 | D4 Ab4 C5 F5 | changes |
| 6 / B3 | Bmaj7 | Drop 3 | 0 / 3 / +0 | Eb4 Bb4 B4 Gb5 | changes |
| 7 / C4 | Cm7b5 | Drop 3 | 0 / 3 / +0 | Eb4 Bb4 C5 Gb5 | changes |
| 8 / Db4 | Db7 | Upper Struct | 1 / 4 / -1 | E4 Ab4 B4 F5 | changes |
| 9 / D4 | Ddim7 | Rootless A | 0 / 1 / +0 | F4 Ab4 B4 F5 | extra |
| 10 / Eb4 | Ebm(maj9) | Drop 2 | 0 / 0 / +0 | D4 Eb4 Gb4 Bb4 F5 | changes |
| 11 / E4 | Emaj7 | Rootless B | 1 / 1 / -1 | B3 Eb4 Ab4 Gb5 | extra |
| 12 / F4 | F7 | Quartal | 0 / 0 / -1 | Eb4 Ab4 Db5 Gb5 | changes |
| 13 / Gb4 | Gb7 | Shell | 0 / 0 / +0 | Gb4 Bb4 E5 | extra |
| 14 / G4 | Gm7b5 | Drop 2 | 0 / 0 / +0 | Db4 G4 Bb4 F5 | extra |
| 15 / Ab4 | Ab7 | Upper Struct | 1 / 0 / -1 | B3 Eb4 Gb4 C5 Gb5 | changes |
| 16 / A4 | A7 | Drop 2 | 1 / 1 / -1 | Db4 E4 A4 G5 | extra |
| 17 / Bb4 | Bbm7 | Rootless B | 1 / 1 / -1 | Db4 Ab4 Db5 F5 | changes |
| 18 / B4 | B7 | Rootless A | 1 / 3 / -2 | Eb4 A4 Db5 Gb5 | changes |
| 19 / C5 | Cm7b5 | Drop 3 | 0 / 3 / -1 | Eb4 Bb4 C5 Gb5 | extra |
| 20 / Db5 | Db7 | Rootless A | 1 / 1 / -2 | B3 F4 Ab4 Eb5 | extra |
| 21 / D5 | Ddim7 | Rootless B | 1 / 3 / -2 | B3 F4 Ab4 F5 | extra |
| 22 / Eb5 | Ebm9 | Drop 2 | 0 / 0 / -1 | Db4 Eb4 Gb4 Bb4 F5 | changes |
| 23 / E5 | Emaj7 | Shell | 0 / 0 / -1 | E4 Ab4 Eb5 | extra |
| 24 / F5 | Fm7b5 | Drop 2 | 1 / 3 / -2 | B3 Ab4 Eb5 F5 | extra |
| 25 / Gb5 | Gb7 | Drop 2 | 0 / 0 / -1 | Db4 Gb4 Bb4 E5 | extra |
| 26 / G5 | Gm7b5 | Drop 3 | 0 / 0 / -1 | Bb3 G4 Db5 F5 | extra |

### GIRL IPANEMA — F major

Demo changes (pad IDs, repeated phrases retained): 0, 0, 2, 2, 14, 1, 0, 1, 0, 0, 2, 2, 14, 1, 0, 0, 13, 6, 13, 6, 25, 9, 14, 10, 4, 9, 14, 7, 0.

Chord sequence: Fmaj7 → Fmaj7 → G9 → G9 → Gm7 → Gb7 → Fmaj7 → Gb7 → Fmaj7 → Fmaj7 → G9 → G9 → Gm7 → Gb7 → Fmaj7 → Fmaj7 → Gbmaj7 → B7 → Gbmaj7 → B7 → Gbm7 → D7 → Gm7 → Eb7 → Am7 → D7 → Gm7 → C7 → Fmaj7.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | Fmaj7 | Drop 3 | 0 / 0 / +1 | A3 F4 C5 E5 | changes |
| 1 / Gb3 | Gb7 | Upper Struct | 1 / 0 / +0 | A3 Db4 E4 Bb4 E5 | changes |
| 2 / G3 | G9 | Upper Struct | 1 / 0 / +0 | Bb3 D4 F4 B4 F5 | changes |
| 3 / Ab3 | Ab7 | Drop 2 | 1 / 1 / +0 | C4 Eb4 Ab4 Gb5 | extra |
| 4 / A3 | Am7 | Drop 3 | 0 / 3 / +0 | C4 G4 A4 E5 | changes |
| 5 / Bb3 | Bbmaj9 | Drop 3 | 0 / 1 / +0 | Bb3 D4 F4 A4 C5 | extra |
| 6 / B3 | B7 | Rootless B | 1 / 3 / -1 | A3 Gb4 Db5 Eb5 | changes |
| 7 / C4 | C7 | Rootless B | 1 / 3 / -1 | Bb3 G4 D5 E5 | changes |
| 8 / Db4 | Dbmaj7 | Rootless A | 1 / 1 / -1 | C4 F4 Ab4 Eb5 | extra |
| 9 / D4 | D7 | Rootless B | 0 / 0 / +0 | C4 Gb4 A4 E5 | changes |
| 10 / Eb4 | Eb7 | Rootless B | 1 / 1 / -1 | Bb3 Db4 G4 F5 | changes |
| 11 / E4 | Edim7 | Rootless B | 1 / 3 / -1 | Db4 G4 Bb4 G5 | extra |
| 12 / F4 | Fmaj7 | Shell | 0 / 0 / +0 | F4 A4 E5 | extra |
| 13 / Gb4 | Gbmaj7 | Drop 3 | 0 / 0 / +0 | Bb3 Gb4 Db5 F5 | changes |
| 14 / G4 | Gm7 | Rootless A | 1 / 0 / -1 | Bb3 D4 Bb4 F5 | changes |
| 15 / Ab4 | Ab7 | Quartal | 1 / 0 / -2 | Gb3 E4 B4 A5 | extra |
| 16 / A4 | Am7 | Drop 2 | 1 / 1 / -1 | C4 E4 A4 G5 | extra |
| 17 / Bb4 | Bbmaj9 | Drop 3 | 0 / 1 / -1 | Bb3 D4 F4 A4 C5 | extra |
| 18 / B4 | B7 | Rootless A | 1 / 3 / -2 | Eb4 A4 Db5 Gb5 | extra |
| 19 / C5 | C7 | Rootless B | 1 / 3 / -2 | Bb3 G4 D5 E5 | extra |
| 20 / Db5 | Dbmaj7 | Shell | 1 / 0 / -1 | Db4 C5 F5 | extra |
| 21 / D5 | D7 | Quartal | 0 / 0 / -2 | C4 F4 Bb4 Eb5 | extra |
| 22 / Eb5 | Eb7 | Drop 2 | 1 / 3 / -2 | Bb3 G4 Db5 Eb5 | extra |
| 23 / E5 | Edim7 | Drop 3 | 1 / 3 / -2 | G3 Bb4 Db5 E5 | extra |
| 24 / F5 | Fmaj7 | Rootless A | 1 / 0 / -2 | A3 E4 C5 G5 | extra |
| 25 / Gb5 | Gbm7 | Drop 3 | 0 / 0 / -1 | A3 Gb4 Db5 E5 | changes |
| 26 / G5 | G9 | Rootless B | 1 / 1 / -2 | D4 F4 B4 A5 | extra |

### GIANT STEPS — B major

Demo changes (pad IDs, repeated phrases retained): 6, 9, 2, 5, 10, 4, 9, 2, 5, 10, 1, 6, 0, 5, 10, 4, 9, 2, 8, 1, 6, 0, 5, 10, 8, 1, 6.

Chord sequence: Bmaj7 → D7 → Gmaj7 → Bb7 → Ebmaj7 → Am7 → D7 → Gmaj7 → Bb7 → Ebmaj7 → Gb7 → Bmaj7 → Fm7 → Bb7 → Ebmaj7 → Am7 → D7 → Gmaj7 → Dbm7 → Gb7 → Bmaj7 → Fm7 → Bb7 → Ebmaj7 → Dbm7 → Gb7 → Bmaj7.

| Pad / fixed root | Chord | Voicing | Spread / inversion / octave | Actual notes | Role |
| --- | --- | --- | --- | --- | --- |
| 0 / F3 | Fm7 | Drop 2 | 0 / 0 / +1 | C4 F4 Ab4 Eb5 | changes |
| 1 / Gb3 | Gb7 | Upper Struct | 1 / 1 / +0 | Db4 E4 A4 Bb4 E5 | changes |
| 2 / G3 | Gmaj7 | Drop 3 | 0 / 3 / +0 | B3 Gb4 G4 D5 | changes |
| 3 / Ab3 | Abm7b5 | Drop 2 | 1 / 1 / +0 | B3 D4 Ab4 Gb5 | extra |
| 4 / A3 | Am7 | Drop 3 | 0 / 3 / +0 | C4 G4 A4 E5 | changes |
| 5 / Bb3 | Bb7 | Upper Struct | 1 / 4 / -1 | Db4 F4 Ab4 D5 | changes |
| 6 / B3 | Bmaj7 | Close | 1 / 3 / -1 | B3 Gb4 Bb4 Eb5 | changes |
| 7 / C4 | Cmaj7 | Drop 3 | 0 / 3 / +0 | E4 B4 C5 G5 | extra |
| 8 / Db4 | Dbm7 | Rootless B | 1 / 3 / -1 | B3 E4 Ab4 E5 | changes |
| 9 / D4 | D7 | Quartal | 0 / 0 / -1 | C4 F4 Bb4 Eb5 | changes |
| 10 / Eb4 | Ebmaj7 | Drop 2 | 0 / 1 / +0 | Eb4 G4 Bb4 D5 | changes |
| 11 / E4 | Emaj9 | Rootless A | 1 / 0 / -1 | Ab3 Eb4 B4 Gb5 | extra |
| 12 / F4 | Fm7 | Rootless B | 1 / 3 / -1 | Eb4 Ab4 C5 Ab5 | extra |
| 13 / Gb4 | Gb7 | Shell | 0 / 0 / +0 | Gb4 Bb4 E5 | extra |
| 14 / G4 | Gmaj7 | Drop 2 | 1 / 1 / -1 | B3 D4 G4 Gb5 | extra |
| 15 / Ab4 | Abm7b5 | Drop 2 | 1 / 1 / -1 | B3 D4 Ab4 Gb5 | extra |
| 16 / A4 | Am7 | Drop 3 | 0 / 3 / -1 | C4 G4 A4 E5 | extra |
| 17 / Bb4 | Bb7 | Rootless A | 1 / 3 / -2 | D4 Ab4 C5 F5 | extra |
| 18 / B4 | Bmaj7 | Rootless B | 1 / 3 / -2 | Bb3 Gb4 Db5 Eb5 | extra |
| 19 / C5 | Cmaj7 | Shell | 1 / 0 / -1 | C4 B4 E5 | extra |
| 20 / Db5 | Dbm7 | Quartal | 0 / 4 / -2 | Db4 Gb4 Ab4 B4 E5 | extra |
| 21 / D5 | D7 | Drop 2 | 1 / 3 / -2 | A3 Gb4 C5 D5 | extra |
| 22 / Eb5 | Ebmaj7 | Drop 3 | 1 / 3 / -2 | G3 Bb4 D5 Eb5 | extra |
| 23 / E5 | Emaj9 | Rootless A | 1 / 0 / -2 | Ab3 Eb4 B4 Gb5 | extra |
| 24 / F5 | Fm7 | Rootless B | 1 / 3 / -2 | Eb4 Ab4 C5 Ab5 | extra |
| 25 / Gb5 | Gb7 | Shell | 0 / 0 / -1 | Gb4 Bb4 E5 | extra |
| 26 / G5 | Gmaj7 | Drop 2 | 1 / 1 / -2 | B3 D4 G4 Gb5 | extra |
