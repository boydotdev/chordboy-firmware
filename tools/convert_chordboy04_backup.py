#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Convert data-only ChordBoy 0.4.x CBK1 bank JSON into a ChordBoy backup.

The 8-byte header and 27 five-byte entries are observable in Will's backups.
Mask/octave/spread/inversion/voicing order follows the published pad-memory spec.
The supplied files exercise masks and two adjacent binary shape fields, but no
nonzero octave or voicing. They cannot prove the order of those shape fields.
The report preserves this uncertainty; --shape-order explicitly selects a layout.
No old session, sounds, code, text or other objects are imported.
"""
import argparse
import base64
import json
import struct
import zlib
from pathlib import Path
from chordboy_backup import encode_bank, object_json, encode_slot, encode_origin, FORMAT


def convert(document, shape_order='octave,spread,inversion,voicing'):
    if document.get('format') != 'felucca-backup' or document.get('version') != 1:
        raise ValueError('expected Felucca backup v1')
    if not document.get('firmware', '').startswith(('ChordBoy 0.4', 'ChordBoy 0.3.1')):
        raise ValueError('expected a ChordBoy 0.4.x (or 0.3.1) backup')
    objects = [o for o in document['objects'] if o['id'] == 23]
    if len(objects) != 1:
        raise ValueError('expected exactly one legacy bank object 23')
    obj = objects[0]
    data = base64.b64decode(obj['data'], validate=True)
    if len(data) != obj['size'] or zlib.crc32(data) != obj['crc']:
        raise ValueError('legacy bank outer size/CRC mismatch')
    if len(data) != 144 or data[:8] != b'CBK1\x01\0\x90\0' or data[-1] != 0:
        raise ValueError('unrecognized legacy CBK1 layout')
    order = shape_order.split(',')
    if sorted(order) != sorted(['octave', 'spread', 'inversion', 'voicing']):
        raise ValueError('shape order must name octave,spread,inversion,voicing once each')
    pads = []
    for k in range(27):
        entry = data[8+5*k:13+5*k]
        shape = dict(zip(order, entry[1:]))
        octave = shape['octave']; octave = octave if octave < 128 else octave-256
        pads.append((entry[0], octave, shape['spread'], shape['inversion'], shape['voicing']))
    bank = encode_bank(pads)
    return {'format': FORMAT, 'version': 1, 'firmware': 'FM-1_938',
            'migration': {'source_firmware': document['firmware'], 'source_object': 23,
                          'shape_order': shape_order,
                          'unconfirmed': 'shape field order: supplied data cannot uniquely distinguish spread/inversion or prove octave/voicing',
                          'scope': 'bank only; original session/sounds excluded'},
            'objects': [object_json(0, bank), object_json(4, encode_origin(bank, 'MY 0.4 KEYS')),
                        object_json(16, encode_slot(bank, 'MY 0.4 KEYS'))]}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('input', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('--shape-order', default='octave,spread,inversion,voicing')
    a = ap.parse_args()
    try:
        result = convert(json.loads(a.input.read_text()), a.shape_order)
        with a.output.open('x') as dest:
            json.dump(result, dest, indent=2); dest.write('\n')
    except (ValueError, OSError, KeyError, TypeError) as exc:
        ap.error(str(exc))
    print(f"wrote {a.output}: 27 pads; {result['migration']['unconfirmed']}")


if __name__ == '__main__':
    main()
