# ChordBoy 0.5 installation runbook

Will's unit now runs accepted **ChordBoy 0.5 / FM-1_938**, including the MIDI
congestion repair from source `311b5e0af95f5dcffb440411a17e7e470a56d8e1`.
Task 2450 completed the 0.4.3 → V15 → 0.5 bridge, key restore and approved
repair update; see [DEVICE-LOG.md](DEVICE-LOG.md). Use the repaired package in
[the release record](releases/0.5.md), not the original task-2449 archive.
Already migrated units do not need another V15 bridge for a compatible 0.5 update.

The legacy route below applies to ChordBoy 0.4.3, `FM-1_937`, with a boot stub
at 0x4000. The rebuilt app uses Felucca's direct startup and does not preserve
that stub or implement SAFE MODE. Task 2442 researched this route without
contacting hardware; task 2450 subsequently verified it on Will's unit.

## Felucca's two-stage updater

The inspected source is Felucca 1.6.1: `src/ota.c`, `ota_hw.c`,
`loader/ldr_core.c`, `loader.c`, `tools/fm1_install.py` and `fm1pkg_make.py`.
The host serves requested offsets from the logical package (20 package-marker
bytes removed). Running firmware validates the UFW directory, board length
`0x93000`, loader shape/load address and known official loader or
`FELUCCA-LOADER-1`. It stages the loader at `0xE0000..0xE4FFF`, verifies it,
asks the host for stage-one success, writes the update record at `0xE4F00`
and RAM boot mailbox, then resets into the SPL/update loader.

For an official package, Felucca's entry also requires the whole flash head
`[0,0x4000)` to match the existing device head because the official loader
rewrites it. Own-loader packages instead preserve that head.
Felucca's RAM loader validates board size, device chip-key compatibility and
the full flash.bin CRC before the first app erase. It writes/verifies only
`[0x4000,0x93000)`, skipping already-equal sectors. It leaves SPL/chip config,
storage, samples and preset data outside that range untouched, then clears
update records and resets after host success.

A rejected package before staging changes no flash. A recoverable stage-one
failure after staging erases staging again; the running app continues. Do not
call this generally power-cut-proof: a cut while loader staging/record commit
can require recovery. During **stage two**, the record remains until all app
sectors are verified. If power/USB is interrupted, the next boot returns to
update mode and the CLI can serve the same package again; equal sectors are
skipped. Do not interrupt deliberately or swap packages midway. A broken SPL
or unrecoverable loader requires the hardware recovery tooling referenced in
Felucca's BUILDING.md; the new app adds no custom rescue stub.

## What the command-line installer accepts

`load_package()` accepts a well-shaped model/version marker plus either
Felucca's loader marker or the exact official V15 SHA256 below. `--force` can
bypass the marker gate, but is excluded from this route. Connected device and
package must share model `FM-1`; an `ota-` prefix is normalized. There is no
hard-coded 910/916/938 firmware allowlist. Running stock and compatible custom
M-UPGRADE firmware can provide stage one; a device already in loader mode goes
directly to stage two. The firmware and loader still enforce their own format,
size, head and chip-key checks. The CLI verifies the returning handshake matches
the package identity; a changed cached CoreMIDI port label alone is not success.

The upstream Felucca CLI had no backup/restore option; ChordBoy now adds
`--backup FILE` and `--restore FILE --yes` for identity 938 only. Its `--info` is a live handshake,
not a source check. Never invoke it or enumerate ports during implementation.
The old repo's backup implementation must remain a separate legacy tool; do not
copy it into this clean-room app. This repository supplies a newly written backup and
pad-memory converter based on exported data requirements.

## Legacy 0.4.3 migration route

1. Before any install, save the old session and let the 27-key bank finish its
   quiet save. Keep a stable direct USB data connection and the Mac awake. Use
   the old repo's existing installer to create the backup while 0.4.3 runs.
2. Install the **unmodified official M-VAVE V15** with that same old installer,
   requesting backup in the same operation. From the allowed guide, the backup
   syntax is `PACKAGE --backup DIRECTORY`; use an absolute package path:

   ```sh
   cd <legacy-chordboy-checkout>
   /tmp/chordboy-install-venv/bin/python tools/fm1_install.py <scratch>/task-2432/stock/FM-1.fwsc --backup <scratch>/task-2450/legacy-backup
   ```

   Create/use a venv with `mido` and `python-rtmidi` beforehand. Validate the
   package hash **offline first** with `shasum -a 256 <scratch>/task-2432/stock/FM-1.fwsc`:
   `db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a`.
   This exact hash is the allowlisted V15 in Felucca's installer. A similarly
   named file is insufficient. Preserve every exported object and manifest,
   including the pad bank, and verify backup completion before accepting any
   write prompt. If backup is unavailable or the file hash differs, stop.
   Do not substitute `--force` or erase settings. The old tool remains responsible
   for its own legacy device layout and the V15 transition.
3. Verify restart as official `FM-1_015` using one installer invocation after
   success. If it remains in loader mode, finish the **same V15** package first;
   do not move on to ChordBoy. No repeated probe loop.
4. Use the verified repaired ChordBoy 0.5 package from the
   **new** repo in a task worktree using its Felucca-derived CLI:

   ```sh
   cd ./
   /tmp/chordboy-install-venv/bin/python tools/fm1_install.py ~/fm1-backups/task-2450/chordboy-0.5-panic-fix.fwsc
   ```

   Validate the exact package SHA256 in the release record beforehand; expect
   `FM-1_938` after restart and `ChordBoy 0.5` in the UI (the CLI reports only
   the numeric identity). The package and handshake must agree.
5. If Will wants the old keys restored, use the data-only archive from task 2453:

   ```sh
   /tmp/chordboy-install-venv/bin/python tools/fm1_install.py --restore <artifacts>/task-2453/chordboy-0.4.3-keys-and-user-bank.json --yes
   ```

   This loads active keys and MY 0.4 KEYS into user slot 01, with matching origin;
   it does not import sounds/settings. The report flags unconfirmed legacy
   spread/inversion field order; compare recalled recipes with Will before relying
   on the conversion. A newer backup should be converted and checked instead. Do not apply the old full flash
   backup directly to Felucca layouts or restore the old stub/boot records.
   Retain the original backup as rollback evidence.

The old backup CLI syntax comes from Will's permitted
`task/2436-polish:docs/guide/index.html` requirements; its implementation was not
opened or copied. The final installer task must verify current backup tooling
and backup contents before writing. This is the requested safe bridge, not a
claim that the foundation has tested it on hardware.

## Does a leftover stub matter?

The old stub at 0x4000 is **inside** Felucca's rewritten app interval. Official
V15 replaces the old app region; then Felucca's loader overwrites and verifies
all differing app sectors including 0x4000. `fm1pkg_make.py` creates the new
app-area header and directly placed app at the stock entry mapping
`0x02000120`, with no separate old-stub partition to preserve. Thus the old
stub does not survive as reachable code in a successfully installed new image.
Residual bytes in storage/staging **outside** the app range are not executable
entry points; our new tagged payloads ignore incompatible saved data. Do not
perform an extra manual sector erase. A completed write matters; during an
interrupted install neither old nor new application is assumed runnable.


## Release 0.5 offline verification

The official package at the exact path above was hashed offline during task 2449;
it matches the V15 SHA256 in this runbook. Verify it again before installation.
The release package size/hash and available memory are in `releases/0.5.md`.
Create a task-2450 worktree from the pinned firmware main before using the new CLI.
After the V15 bridge, one `--info` invocation of the new CLI can confirm
`FM-1_015`; the install itself verifies return as `FM-1_938`. Never probe in a loop.
After acceptance, save the session, release notes/stop recording and make a fresh
0.5 backup with `--backup <scratch>/task-2450/chordboy-0.5.json`.
