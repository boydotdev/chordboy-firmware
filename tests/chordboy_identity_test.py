# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Discovery uses a fake backend only: never imports mido or probes hardware."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import fm1_install as installer

class Backend:
    def input_names(self):
        return ['ChordBoy FM-1', 'Felucca', 'FM-1', 'other synth']

assert installer.Updater(Backend()).candidates(True) == ['ChordBoy FM-1', 'Felucca', 'FM-1']
assert installer.PORT_RE.search('ChordBoy FM-1')
identity = (Path(__file__).resolve().parents[1] / 'firmware/chordboy/identity.h').read_text()
assert '#define CHORDBOY_ID "FM-1_938"' in identity
pkg = Path('build/chordboy.fwsc')
if pkg.exists():
    assert installer.product_of(pkg.read_bytes()) == 'FM-1_938'
print('ChordBoy package/installer identity and cached-name discovery PASS')

class Link:
    def __init__(self):
        self.packet = None
    def drain(self):
        self.packet = None
    def send(self, data):
        assert data == installer.HS_QUERY
        body = bytearray([0, 0x59, 0x11, 28, 0, 0])
        body += b'FM-1_938'.ljust(27, b'\0')
        body.append(~sum(body[6:]) & 255)
        self.packet = b'\xF0' + installer.pack7(body) + b'\xF7'
        return True
    def read(self, timeout):
        packet, self.packet = self.packet, None
        return packet
    def close(self):
        pass

class NamedBackend:
    def __init__(self, name):
        self.name = name
    def input_names(self):
        return [self.name]
    def output_names(self):
        return [self.name]
    def open(self, input_name, output_name):
        assert input_name == output_name == self.name
        return Link()

for name in ('ChordBoy FM-1', 'Felucca', 'FM-1'):
    device = installer.Updater(NamedBackend(name)).find()
    assert device and device.id.text == 'FM-1_938' and not device.id.loader
    assert installer.model_of(device.id.text) == 'FM-1'
print('ChordBoy fake-backend handshake under branded and cached port names PASS')
