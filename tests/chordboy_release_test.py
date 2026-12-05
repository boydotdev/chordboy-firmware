# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Offline release gate: source banks in the app and exact app/loader in the package."""
import hashlib
import os
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from gen_factory_banks import read_source, payload
import fm1pkg_make as package
from fm1_install import product_of

root = Path(__file__).resolve().parents[1]
app = (root / 'build/chordboy.bin').read_bytes()
loader = (root / 'build/loader/ota.bin').read_bytes()
raw = (root / 'build/chordboy.fwsc').read_bytes()
banks = read_source()
expected = b''.join(payload(b) for b in banks)
assert app.count(expected) == 1, 'device image factory payloads differ from source'
names = b''.join(b['name'].encode().ljust(17, b'\0') for b in banks)
assert app.count(names) == 1, 'device image factory names differ from source'
for b in banks:
    print(f"device factory bank: {b['name']} source bytes PASS")
package.SDK = Path(os.environ.get('AC79_SDK', str(Path.home() / '.cache/chordboy-firmware-sdk')))
assert product_of(raw) == 'FM-1_938'
assert raw == package.ufw(package.flash_image(app, package.KEY), loader, 'FM-1_938'), 'package does not contain the checked app/loader/SDK inputs'
print(f'build/chordboy.fwsc {len(raw)} bytes SHA256 {hashlib.sha256(raw).hexdigest()}')
print('Release package / all ten factory banks PASS (offline; no MIDI backend)')
