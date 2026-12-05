# ChordBoy 0.5 identity

Reserve **FM-1_938** for the rebuilt ChordBoy family. It is a fixed product
identity, independent of semantic release version, replacing legacy 937.
`firmware/chordboy/identity.h` is the source of truth:

| Field | Value |
| --- | --- |
| Package marker and running SysEx handshake | `FM-1_938` |
| Version/INFO/display | `ChordBoy 0.5` |
| USB manufacturer | `ChordBoy` |
| USB product | `ChordBoy FM-1` |
| Release package | `chordboy.fwsc` |

Task 2444 wires this header into the default ChordBoy app build, OTA handshake,
version and guarded USB descriptors. The explicit `--app felucca` baseline still
reports `FM-1_900` / `v1.6.1`. Keep Felucca's loader `ota-FM-1_015`,
`FELUCCA-LOADER-1` marker and descriptor layout unchanged. USB VID stays
`0x1209`, app PID `0x0001`, loader PID `0x0002` (usb.c/loader.c); do not
substitute the stock device VID or legacy app descriptors.
The marker identifies the actual Felucca loader protocol, not the app brand.

## Collision audit (2026-10-14)

Felucca `tools/build.py` encodes releases as `FM-1_9XY`: X/Y are the one-digit
major/minor; patch, fourth component and suffix do not change identity. Default
nonrelease is 900. Local upstream tags show Felucca 1.x families 1.0, 1.1, 1.4,
1.5 and 1.6: 910, 911, 914, 915, 916. In particular 1.6.1 is 916.
The 1.x scheme can occupy 910..919; it cannot be 938.

Known identity to recognise/refuse for ChordBoy backup/restore: **ChoralRoot
FM-1_920**. It is not this product or a supported source format. Other known
identities are legacy ChordBoy 937, earlier custom firmware 996 and official
V15 015. These came from the allowed requirements; no legacy source was read.

[Sloop's build](https://github.com/isod89/sloop-fm1/blob/d315ad88c5fbaad232ce9426b06db66395bd87db/tools/build.py)
at d315ad88 uses the same major/minor formula; its published tags through 2.6
occupy 920..926 (2.4.1 belongs to 924). Dev builds use 900.
[Melodee's build](https://github.com/keremimo/melodee/blob/16daf99ea797f2e4f6b5e40065942df3648d08b9/tools/build.py)
at 16daf99e allows a two-digit minor, and when a patch is specified uses a
zero-padded two-digit minor plus patch: 1.2.1 → 91021; 0.11.1 → 90111.
Its tags through 1.4.0-rc.4 have no major-3/minor-8 release; 938 is unoccupied.
The GitHub tag inventories and an exact identity web search found no known 938
firmware. This is an evidence-based choice, not a central registration: recheck
before release, and do not invent future arithmetic version identities.

Felucca's CLI checks the model prefix (`FM-1` vs `ota-FM-1`) and loader marker,
not a hard-coded app version allowlist. The new product name still contains
`FM-1`, matching its port discovery regex. Add a fake-backend branding test in
the shell task; preserve legacy cached-name matching. Identity text is not
proof that a package can safely replace the old 0x4000 stub layout:
use [the official V15 bridge](INSTALL.md).
