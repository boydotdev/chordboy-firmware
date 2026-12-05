# Portable chord core

`firmware/chordboy/chord_core.{h,c}` implements harmony and physical pad state
without HAL, DSP, allocation, platform headers or global mutable state. Its behavior reference is
Will's web original (`~/code/chordboy`, reviewed at
`74cad16f20ca9169d48bfc52d3dacd5fed66c8d9`); no legacy firmware source was used.

## Calling contract

One audio control context owns `cb_core_t`. Call `cb_core_init` with a copied
owner-aware sink; the initial bank is 27 major triads, and pad 7 (physical C4) is
selected silently. All pad arguments are indices 0..26. Physical MIDI identity
is always 53 + index; octave is applied during voicing. Incoming raw MIDI notes
belong to the output adapter, not to this pad API.

Press selects/recalls and claims the voiced pitches. Repeated presses of an
already-held pad emit no duplicate claims. Velocity must be 1..127. Release uses
recorded claims, so an octave edit cannot strand notes. Releasing the selected
pad falls back to the most recent remaining held pad; after the final release,
focus stays on that pad. Held press ages are bounded by 26, independent of the
total press counter's rollover.

Edit the selected pad with `cb_core_set_pad` or `cb_core_toggle`, passing
`cb_core_selected`. Explicit edits to any pad are supported for bank tools.
Only that pad is revoiced if held; a released pad changes silently. Unchanged
pitches retain their claims and velocity; removed pitches are released before
new pitches are claimed. `cb_core_reset_key` restores only the selected memory.
No-op edits and selection leave `dirty` unchanged. Real memory edits set it.
A successful quiet `cb_core_set_bank` validates/replaces the bank and clears it;
held pads cause `CB_BUSY`. The persistence adapter may clear `dirty` after a
successful save of the current bank at the control boundary. A stale snapshot
must not acknowledge newer edits.

`cb_core_set_bare(1)` makes every unmodified pad play only its octave-adjusted
root, bypassing style/spread/inversion. Modified pads still play chords. This
setting revoices affected held pads but does not dirty the bank. PANIC releases
all claims while preserving bank, dirty status, Bare Key and focus. Performance
mode belongs to the app/scheduler and is unaffected by core panic.

Each sink event carries owner `pad+1`. Multiple owners of one pitch remain
separate claims. **The output adapter must aggregate per destination/channel/
pitch**, start a pitch on its first claim, and end it on its last claim. The core
must report every owner's transition so schedulers and raw-MIDI owners can share
the same adapter. Ordinary pad edits do not request retrigger. A null sink is
valid for state/preview-only use. Sink callbacks must not reenter the core.

`cb_chord_build` is a pure builder for any MIDI root plus a valid pad memory.
The quality table covers every four-bit mask, including the sus/diminished
family for SEL+ENV. Styles run before spread, then inversion. Intermediate
notes preserve the web helper fallbacks, supplied ninths, clamp points and
duplicates; final output is clamped, sorted and deduplicated. Inversion storage
is 0..4 and wraps by the styled note count before final deduplication.
`cb_chord_name` is the single ASCII UI naming API: sharps, `C` for a major triad,
`F#m7b5`, `A9sus4`, `F#m(maj9)`. Names describe quality, independent of style.

## Bank payload version 1

This 147-byte payload is independent of C struct layout. Task 2447 wraps it in
Felucca's validated A/B commit records; this module performs no storage I/O.
Bare Key and performance mode are settings and are excluded.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 4 | ASCII `CBKB` |
| 4 | 2 | Little-endian version, currently 1 |
| 6 | 2 | Little-endian total length, exactly 147 |
| 8 | 135 | 27 physical-pad records in index order, five bytes each |
| 143 | 4 | Little-endian CRC-32/ISO-HDLC of bytes 0..142 |

Each record is modifier mask (0..15), two's-complement octave (-3..3), spread
(0..3), inversion (0..4), voicing enum (0..7). CRC uses reflected polynomial
0xEDB88320, initial 0xFFFFFFFF, final XOR 0xFFFFFFFF. Unknown versions, wrong
magic/length/CRC, truncation, trailing bytes and invalid fields are rejected.
Deserialization leaves its destination untouched on failure. Serialization
accepts capacity >=147, writes exactly 147 bytes and leaves the bank unchanged.
`CB_BANK_CODEC_VERSION` and persistence's `CB_BANK_SCHEMA` are both currently 1;
keep them coordinated if the payload changes. No legacy format is accepted.

## Host verification

Run `./tools/host_tests.sh --core-only` for strict C99 and sanitizer runs without
platform build artifacts, or `AC79_SDK=... ./tools/host_tests.sh` for these plus
Felucca's full host suite. On macOS 27 the existing runner substitutes UBSan for
the broken ASan runtime; Linux retains ASan+UBSan.

The suite checks 17,920 web-generated voicing goldens, the full sixteen-mask
interval/name table, all 483,840 playable pad/octave/mask/style/spread/inversion
combinations for bounded sorted unique notes, Bare Key, ownership aggregation,
held/silent edits, reset, focus fallback, panic and 20,000 deterministic event
sequences. Codec checks cover round trips, every truncated length, every
single-bit mutation, unsupported headers and all pad fields with valid CRCs.
Regenerate the checked-in goldens with the command in
`tests/gen_chordboy_goldens.ts`; regeneration was byte-for-byte identical.

The new core also passes ASan+UBSan under Linux in the Lenovo's `fm1-build`
container. A separate strict C99 JieLi pi32v2 compile passes; the unlinked core
object has 3,188 bytes of code/constant data (before linker alignment/GC).
`cb_core_t` is caller-owned: 540 bytes on pi32v2, 552 on the 64-bit Mini. Bank
memory is 135 bytes; encoded bank is 147 bytes. There are no core globals in RAM.
The compiler emits normal `memcpy`/`memset` calls for struct assignments; the
Felucca runtime supplies these, while the source needs no `string.h`. The device
composition still builds stock Felucca until task 2444 integrates ChordBoy, so
its flash/RAM budgets do not yet include a linked core.

Task 2445 adds `cb_chord_inversions(memory)`: the styled tone count before
spread, inversion and final pitch deduplication (1..5 for current styles).
K3 wraps by this count. Upper Structure can contain a repeated pitch, so the
final preview count is not always the inversion modulus. Existing builders,
bank encoding and voicing goldens are unchanged.


### Task 2453 modal Quartal correction

Minor Quartal now starts at the pad root with intervals 0, 5, 10, 15, 19:
D–G–C–F–A is a rooted Dm11/So What sound. 9sus4 Quartal uses 0, 5, 10, 14, 19:
D–G–C–E–A. This intentionally changes the web's old minor-third-start minor
stack and seventh-start sus stack, which did not identify the intended modal
tonic when played without bass. Existing saved minor/sus Quartal memories adopt
the correction; the bank payload/version, other styles, and transform order
are unchanged. There are 16,800 unchanged web-golden cases plus 20,480 independent
modal/transform cases. Actual factory pitches and musical context are in BANKS.md.
