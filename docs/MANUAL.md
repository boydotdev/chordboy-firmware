# ChordBoy 0.5 · player’s manual

Turn MASTER down before first listening. Start with ANALOG / SOFT PAD.
Press a piano key: each of the 27 keys, F3–G5, remembers its own chord.
Release to stop. The last selected key remains available for silent editing;
its grey preview says READY.
The home background glows in the chord’s note colours (lowest, middle and top
voices) and drifts when Motion is on. The piano lights show active pitches; the warm
arrow means a wide voicing extends beyond the displayed two octaves.

## Every control

| Control | Action |
| --- | --- |
| 27 piano keys | Play/select a remembered chord. Multiple held keys keep independent chords. |
| FX | Performance press toggles minor immediately. Hold opens FX, reverting that press's toggle. |
| SEL | Performance press toggles b7 immediately. Hold opens BANKS, reverting that press's toggle. |
| ENV | Performance press toggles maj7 immediately. Hold opens the envelope editor, reverting that press's toggle. |
| LFO | Performance press toggles 9 immediately. Hold toggles LATCH, reverting that press's toggle. |
| K1 / K2 / K3 / K4 | Performance: octave −3…+3 / spread 0…3 / inversion / voicing. PATCHES: Distortion / Chorus / Delay / Reverb sends. FX/editor/motion panels: the four labelled values. |
| SELECT | Performance: tempo 40–240 BPM when no physical key is held; manual strings while a key is held. On pages: selects the page or item. |
| PRESETS | Browse factory then user sounds within the engine. On FX: change FX page. |
| GLO then PRESETS | Browse ten engines. HOME returns to performance. |
| EDIT | Open attack/decay/sustain/release (K1–K4). On FX: undo patch FX instead. |
| GLO then FX | Open FX. Press GLO first and keep it held while pressing FX. |
| GLO then LFO | Toggle LATCH. GLO+SEL/ENV have no extra action. |
| GLO tap | Open Options. |
| HOME tap | Return to performance, including with keys held; cancel a sound-discard prompt. |
| SAVE tap | On FX, envelope editor or sound browser: save a user patch. Elsewhere no tap action. |
| SAVE hold | Save the session. In BANKS: store the keys in the selected user slot. |
| GLO then SAVE, hold both 1 second | Revert to the saved session and latest autosaved keys. |
| SEQ tap | Open SEQUENCE with recording disarmed. |
| GLO then SEQ | Open BANKS (alias for SEL hold). |
| PLAY | Start / stop the sequence. In BANKS: load. |
| ARP tap / hold | Toggle ARP / show arp controls while held. In BANKS: press undoes the last load. |
| REC tap | Open SEQUENCE and arm recording; tap again to disarm. In BANKS: clear a user slot with two taps. |
| REC hold, twice within 3 s | In SEQUENCE: clear every step. |
| OCT+ tap / hold | Toggle ARP / show its four controls. |
| OCT− tap / hold | Cycle STRUM → NONE → off / show strum controls. |
| Both OCT buttons | Immediate PANIC. Release promptly unless deliberately entering update mode. |
| ALGORITHM | In performance, step the selected key through all 16 qualities; clockwise advances. |
| MASTER | Output volume. |

The large selectors turn; they are not push buttons. A clean tap is **under
250 ms**; a hold opens at **400 ms**. Moving a knob, touching a key or combining
buttons while ARP or an OCT button is down consumes its tap. Release between actions.
HOME/GLO/SEQ and patch SAVE/EDIT taps work while a chord is already held.
FX/SEL/ENV/LFO holds also work on other pages; there is then no chord toggle
to revert. A hold fires once and does not also tap. Releasing ARP or an OCT
parameter hold returns to performance.

## Chord colours and shape

The four toggles combine. These are the sixteen qualities, before voicing;
all unlisted toggles are off:

| Toggles on | Quality | Toggles on | Quality |
| --- | --- | --- | --- |
| none | major | LFO | add9 |
| FX | minor | FX LFO | m(add9) |
| SEL | 7 | SEL LFO | 9 |
| FX SEL | m7 | FX SEL LFO | m9 |
| ENV | maj7 | ENV LFO | maj9 |
| FX ENV | m(maj7) | FX ENV LFO | m(maj9) |
| SEL ENV | sus4 | SEL ENV LFO | 9sus4 |
| FX SEL ENV | m7b5 | FX SEL ENV LFO | dim7 |

ALGORITHM cycles major → add9 → maj7 → maj9 → 7 → 9 → sus4 → 9sus4 →
minor → m(add9) → m7 → m9 → m(maj7) → m(maj9) → m7b5 → dim7 → major.
It edits the same four bits shown by the chips; counterclockwise goes backwards.

K4 cycles Close, Drop 2, Drop 3, Rootless A, Rootless B, Shell, Quartal and
Upper Struct. Drop voicings lower an inner tone; rootless shapes omit the root;
Shell concentrates the defining tones. Quartal and Upper Struct deliberately
recolour the chord. Minor Quartal gives a rooted So What stack; 9sus4 Quartal
gives a rooted sus9 stack. Read the actual note names, not just the chord label.
K2 raises alternating voices in octave steps; K3 moves through the current
voicing’s inversions. These controls affect only the selected memory and also
work after releasing it. Notes are bounded to MIDI 0–127.

LFO hold (or GLO+LFO) toggles LATCH, which keeps released chords. The next new key replaces released chords;
keys still under your fingers remain independent. Turning LATCH off releases
retained chords. Changing sounds or PANIC clears all owners and LATCH; press
keys again to restart. Local polyphony is 8 for ANALOG/PHASE/LOFI/SAMPLE/TRIO/WHEEL,
6 for FM6, 4 for VOICE and 3 for GRAIN/PHYS. Large chords can steal local voices;
outgoing MIDI still represents the whole chord.

## Arp, strum and manual strings

| Hold | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| ARP / OCT+ | Rate: 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T | Up / Down / Up-down / Random / As-played / Chord-repeat | Gate 1–200% | Range 1–3 octaves |
| OCT− | Interval 1–1000 ms at 120 BPM | Up / Down / Alternate | Humanize 0–100% | Let Ring off/on |

Fresh defaults: ARP **1/8, Up, 70%, 1 octave**; STRUM **40 ms, Up, 0%, Ring off**.
Strum timing scales with tempo (40 ms at 120 BPM becomes 80 ms at 60 BPM).
As-played currently follows the sorted voiced order, the same as Up. STRUM is
one accumulating sweep. Let Ring keeps released sweeps until the next key;
it is separate from LATCH. Turning Ring off or leaving STRUM releases its retained
notes unless LATCH also retains them.

In **NONE**, held keys are silent until you turn SELECT. In any performance mode,
SELECT plucks the newest physically held key: sounding strings are two detents
apart, with silent gaps and silent stops at the edges. Reverse direction to
repluck. The first turn suspends that key’s automatic pattern until release;
other held keys continue. Plucks ring until physical release, even with LATCH
or Let Ring. With no physical key held, SELECT changes tempo instead.

## Sequencer

SEQ tap opens SEQUENCE without arming recording. The sequencer plays your keys' chords in steps. A step holds one of the 27
keys, a **rest** or a **tie**. A tie keeps the previous step's chord held. A
step plays the key's chord as it is when the step comes up, so editing a key
also changes the steps that use it.

- **PLAY** starts from step 1 and stops. A playing sequence shows **SEQ** and
  its step number on the main screen.
- **REC** opens SEQUENCE and arms recording. HOME closes it and disarms.
- **Step edit** (armed, stopped): SELECT picks a step, a key writes its chord
  there and moves to the next step, OCT− writes a rest, OCT+ writes a tie.
- **Live recording** (armed, playing): play keys in time. A key lands on the
  nearest step: the current step in its first half, otherwise the next one.
  Holding a key writes ties across the steps it covers.
- **K1** sets the length, 1–64 steps (initially 16). **K2** sets the step rate:
  1/4, 1/8 or 1/16 (initially 1/16). SELECT moves the step cursor.
- **Clear:** in SEQUENCE, hold REC, then hold it again within 3 seconds. Length
  and rate stay.

While it plays, the home screen follows the sequenced chord — name, note list, piano and Color Splash — unless you hold a key, which wins. Sequenced chords go through ARP and STRUM like a held key, and use the PATCHBOY
channels when MIDI Out is PATCHBOY. Keys you play live sound on top. A key the
sequence is playing stays down until the sequence's next step, even if you
release it.

The sequence follows MIDI Clock. On Internal, PLAY also sends MIDI Start and
Stop over USB. On USB or TRS clock, PLAY arms the sequence and it runs while the
external clock runs; an external Start restarts it from step 1. PANIC stops it.

Each key bank has its own sequence. Storing a bank in a user slot stores the
sequence with it. Loading a user bank loads its sequence. Loading a factory bank
clears the sequence; ARP in BANKS undoes the load, sequence included. Stop the
sequence before loading or storing a bank. Sequences autosave when playback is
stopped and the unit is quiet.

## Sounds, envelope and FX

PRESETS opens the sound list; F/U marks factory/user. GLO+PRESETS chooses
ANALOG, PHASE, LOFI, SAMPLE, VOICE, TRIO, WHEEL, GRAIN, PHYS or FM6.
In PATCHES, K1–K4 edit Distortion, Chorus, Delay and Reverb sends directly;
the bottom line shows the edited value for 1.5 seconds. SAVE keeps these edits.
All browsed sounds use polyphonic playing. ENV hold or EDIT opens the focused envelope
editor: attack, decay, sustain, release. This is the available sound editor.

FX hold (or GLO first + FX) opens effects. SELECT or PRESETS cycles the six pages; K1–K4
change the labelled values while notes continue:

| FX page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| INSERT | Type | A | B | C |
| INSERT MIX | Mix | — | — | — |
| SENDS | Distortion | Chorus | Delay | Reverb |
| GLOBAL CHORUS | Rate | Depth | — | — |
| GLOBAL DELAY | Synced time | Feedback | Colour | Return mix |
| GLOBAL REVERB | Room / Spring / Hall | Size | Damping | — |

Insert types: OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASR, FLANG, CHOR. A/B/C mean
Drive/Tone/Level for distortion types, Bits/Rate/LPF for CRUSH, and
Rate/Depth/Feedback for modulation types. Delay uses straight, triplet or dotted
beat divisions. Patch FX and envelope edits add `*` to the sound name. HOME
keeps edits. EDIT tap **on FX** restores the last loaded/saved patch FX, keeping
held notes; it does not undo the envelope or global FX.

To keep a sound, tap SAVE on FX, the editor or sound browser. A factory patch
gets the first free U01–U32 slot and a source-based name such as SOFT PAD 2.
A user patch asks **OVERWRITE Uxx?**; tap SAVE again to confirm or HOME to cancel.
When all slots are full, a factory save proposes U01 and also requires confirmation.
Release keys and let tails fade: the captured sound writes after quiet. Later
edits remain modified if they differ from that snapshot. A failed write leaves
the old slot intact; retry deliberately.

Changing a modified sound first asks **DISCARD EDITS?** (also used for envelope
edits). A second PRESETS turn confirms; HOME cancels. Playing and navigating
do not discard edits. User-patch saves include patch FX, not shared global FX.
Hold SAVE to keep the whole session, including an unsaved patch’s exact edited
sound and global FX. Without that save, unsaved session/patch changes are lost
on restart or session revert.

## Bank library

SEL hold opens BANKS; GLO first + SEQ is an alias. SELECT browses **ten factory banks then USER 01–16**. PLAY loads
the highlighted bank; ARP undoes the last load once. Release held, latched or
ringing keys (or PANIC) before load/undo. Highlighting does not audition: keys
still play the current bank. Loading waits for quiet and then autosaves the keys.
It changes no sound, FX, tempo or motion settings.

| Standard | Display name |
| --- | --- |
| Autumn Leaves | AUTUMN LEAVES |
| All the Things You Are | ALL THE THINGS |
| Blue in Green | BLUE IN GREEN |
| Maiden Voyage | MAIDEN VOYAGE |
| So What | SO WHAT |
| Solar | SOLAR |
| Stella by Starlight | STELLA |
| ’Round Midnight | ROUND MIDNIGHT |
| The Girl from Ipanema | GIRL IPANEMA |
| Giant Steps | GIANT STEPS |

These are compact practice changes, with extra colours on the remaining keys.
See [BANKS.md](BANKS.md) for every pad and its actual notes. Fresh keys are
major triads; no standard loads automatically on a fresh installation.

To **store**, select a user slot and hold SAVE. An occupied slot needs a second
separate SAVE hold within three seconds. To **clear**, tap REC twice within
three seconds. Scrolling, HOME or waiting cancels confirmation. Factory banks
are read-only. The header shows the origin name plus `*` if the current keys
differ; returning all values removes the star. Undo survives only in RAM,
is replaced by the next load, and is cleared by restart or restore. Hold SAVE
outside BANKS to persist the origin name with the session.

## What saves

| Change | When it becomes durable |
| --- | --- |
| The 27 key recipes | Automatically: ≥1.5 seconds after the last edit, ≥1 second quiet, and ≥2 seconds between attempted flash transactions. |
| User bank slot | Explicit store/clear in BANKS, after quiet. |
| User patch | SAVE tap on sound pages, after quiet. |
| Settings, tempo/mode, current edited sound, global FX, bank origin | SAVE hold outside BANKS, after quiet. |
| LATCH, held notes, wheel positions, bank undo | Transient; never restored as sounding notes. |

Recording USB audio, incoming/held notes, effect tails or running external
transport can defer flash writes. Let the pending save finish before power-off.
A/B copies protect each record; a session spans separate records, so a power cut
between saves can retain newer keys with an older session. GLO then SAVE held
one second loads the saved session **and latest autosaved keys**: it is not a
way to recover a key edit already autosaved. Calibration is stored separately.

## Options and connections

GLO tap → SELECT chooses a row → any K1–K4 changes its value; HOME returns.
These are all ten Options rows in 0.5:

| Option | Values / action |
| --- | --- |
| Bare Key | Off / On. On makes keys with all four modifiers off play only their root with its octave shift; coloured chords and recipes are preserved. |
| Reset Key | Reset selected recipe with two OCT+ taps within two seconds. Autosaves. |
| Velocity | 1–127 (initially 100). |
| MIDI Out | Off / On / PATCHBOY / MATRIX (initially On), USB only. PATCHBOY sends each chord voice on its own channel: the lowest note on MIDI Channel, the next on Channel+1, up to 8 voices. MATRIX uses the ROUTING screen. |
| MIDI Channel | Output 1–16 (initially 1). With PATCHBOY it is the first of 8 channels, shown as a range such as 1-8 (wraps after 16). With MATRIX this row shows ROUTING: OCT+ opens the routing screen. |
| MIDI In | 1–16 / Omni (initially Omni); USB and TRS notes play the sound directly, not the chord recipes. |
| MIDI Clock | Internal / USB / TRS (initially Internal). Internal emits USB clock; external follows the selected input. |
| Motion | On / Off; Off freezes mascot animation and background drift. |
| Color Splash | On / Off (initially On); chord-coloured glow behind the home screen. |
| About | K1–K4 browse version and credit pages. |

**MATRIX routing.** Eight destinations, D1–D8. Each has a MIDI channel and the
voices that feed it. A voice can feed several destinations (fan-out), and
several voices can share one destination (merge). Example: voices 1–3 on
channel 1 for a pad, plus all voices on channel 5. ARP and STRUM stay global:
every destination plays what the global mode plays. On the ROUTING screen,
SELECT picks the destination, K1 sets its channel, K2 moves the voice cursor
and K3 turns that voice on or off. HOME leaves. Notes held when you change the
routing are released. The first time you pick MATRIX it starts as a copy of
PATCHBOY. The matrix is saved with your settings (hold SAVE).

PATCHBOY is for multitimbral synths such as the OP-XY, whose tracks 1–8
listen on channels 1–8 by default: set a different sound on each track and
each chord voice plays its own patch. Voices are chord tones low to high
after voicing, spread and inversion. A held note keeps its channel until it
is released, even if an edit reorders the chord. Arp octave copies use their
chord tone's channel. Strum and SELECT plucks use the string's channel.
PANIC sends note-offs, then sustain off, all notes off and all sound off on
all 8 channels.

Hold time, USB rate preference and other encoded session fields are not exposed
as additional Options rows in this release. There is no whole-bank reset,
looper, bass part, scale/key quantizer or second-part page.

The rear audio output follows MASTER. USB carries MIDI and master audio capture
at 44.1/48 kHz, chosen by the recording host; it does not play host audio into
the synth. TRS is MIDI **input only**. Incoming notes are not echoed to USB.
Sustain, ±2-semitone bend, expression, mod wheel and channel pressure affect the
sound. External clock Stop or a gap over 500 ms panics; check the selected source
if an arp stops. No Bluetooth/Wi-Fi is enabled.

## Back up, restore and rescue

With 0.5 connected, the new CLI can back up current RAM keys/origin, saved
session, user patches and all user banks. Save the session first if you want
its current sound/settings included. Calibration is deliberately excluded.

```sh
python3 tools/fm1_install.py --backup /absolute/path/chordboy-backup.json
python3 tools/fm1_install.py --restore /absolute/path/chordboy-backup.json --yes
```

Use a fresh backup filename. A full archive restores empty bank slots as empty;
older archives without bank slots leave them alone. Release keys, stop external
transport/USB recording, and allow quiet before restoring. If a commit reply is
lost, inspect a fresh backup before retrying. Never restore an old raw flash dump.
The 0.4 converter imports keys only; its legacy shape-field uncertainty remains
in the conversion report. See [INSTALL.md](INSTALL.md) before an update.

**Stuck notes:** press both OCT buttons and release; PANIC preserves recipes.
If held, a warning appears at two seconds; continuing beyond five seconds enters
UBOOT update mode. Release before the countdown ends to cancel update entry.
**Incorrect button mapping:** power on holding the two physical OCT buttons.
Teach fourteen button labels and seven clockwise encoder directions. Any piano
key or 30 seconds idle cancels and restores the previous calibration.
Two failed starts trigger the platform’s UBOOT rescue. Watchdog/fault guards
remain Felucca’s. There is no extra boot stub or SAFE MODE in ChordBoy 0.5.

The splash lasts 1.2 seconds; local input skips it. Sixty seconds without local
input or owned notes shows idle art; local input or incoming notes wakes it.
