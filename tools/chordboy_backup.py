# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
"""Portable ChordBoy records and object transfer; no MIDI backend is opened here."""
import base64
import binascii
import json
import struct
import time
import zlib

BANK_SIZE, SESSION_SIZE, ORIGIN_SIZE, SLOT_SIZE = 147, 360, 36, 176
PATCH_BANK_SIZE = 3080
SEQ_STORE_SIZE, SEQ_RECORDS, SEQ_STEPS = 1134, 17, 64
ROUTE_SIZE, ROUTE_COUNT = 28, 8
OBJECT_SIZES = {0: BANK_SIZE, 1: SESSION_SIZE, 2: PATCH_BANK_SIZE, 3: PATCH_BANK_SIZE, 4: ORIGIN_SIZE,
                5: SEQ_STORE_SIZE, 6: ROUTE_SIZE, **{i: SLOT_SIZE for i in range(16, 32)}}
OPTIONAL_OBJECTS = {5, 6}  # sequences / MIDI routing: absent on older firmware
FORMAT = 'chordboy-backup'


def encode_bank(pads):
    if len(pads) != 27:
        raise ValueError('bank needs 27 pads')
    body = bytearray(b'CBKB\x01\0\x93\0')
    for pad in pads:
        m, o, s, i, v = pad
        if not (0 <= m <= 15 and -3 <= o <= 3 and 0 <= s <= 3 and 0 <= i <= 4 and 0 <= v <= 7):
            raise ValueError(f'invalid pad: {pad}')
        body.extend((m, o & 255, s, i, v))
    return bytes(body) + struct.pack('<I', zlib.crc32(body))


def validate_record(object_id, data):
    if object_id not in OBJECT_SIZES or len(data) != OBJECT_SIZES[object_id]:
        raise ValueError('unknown object or wrong size')
    if object_id in (2, 3):
        if struct.unpack_from('<IHH', data) != (0x31425055, 192, 16):
            raise ValueError('user patch bank layout mismatch')
        # Felucca tolerates invalid individual slots, preserving healthy neighbours.
        return data
    magic = (b'CBKB' if object_id == 0 else b'CBS1' if object_id == 1 else b'CBO1' if object_id == 4 else
             b'CBSQ' if object_id == 5 else b'CBRT' if object_id == 6 else b'CBUS')
    if data[:4] != magic or (data[4] != 1 or data[5] > (1 if object_id >= 16 else 0)) or struct.unpack_from('<H', data, 6)[0] != len(data):
        raise ValueError('record schema or length mismatch')
    if zlib.crc32(data[:-4]) != struct.unpack_from('<I', data, len(data)-4)[0]:
        raise ValueError('record CRC mismatch')
    if object_id == 0:
        pads = []
        for k in range(27):
            m, o, s, i, v = data[8+5*k:13+5*k]
            pads.append((m, o if o < 128 else o-256, s, i, v))
        encode_bank(pads)  # semantic validation as on firmware restore
    elif object_id == 6:
        if any(data[8+2*d] > 15 for d in range(ROUTE_COUNT)):
            raise ValueError('invalid routing channel')
    elif object_id == 5:
        for r in range(SEQ_RECORDS):
            q = data[8+r*(2+SEQ_STEPS):8+(r+1)*(2+SEQ_STEPS)]
            if not (1 <= q[0] <= SEQ_STEPS and q[1] <= 2 and all(v < 27 or v in (0xFE, 0xFF) for v in q[2:])):
                raise ValueError('invalid sequence record')
    elif object_id == 4:
        decode_name(data[8:25])
        if any(data[25:28]):
            raise ValueError('invalid origin padding')
    elif object_id >= 16:
        name = decode_name(data[8:25])
        if bool(name) != bool(data[5]):
            raise ValueError('invalid slot occupancy/name')
        validate_record(0, data[25:172])
    else:
        b = data
        bpm, hold = struct.unpack_from('<HH', b, 16)
        speed = struct.unpack_from('<H', b, 25)[0]
        params, globals_ = struct.unpack_from('<HH', b, 32)
        if not (b[8] <= 1 and 1 <= b[9] <= 127 and b[10] <= 15 and b[11] <= 16 and
                b[12] <= 3 and b[13] <= 2 and b[14] <= 1 and b[15] <= 1 and
                40 <= bpm <= 240 and 250 <= hold <= 2000 and b[20] <= 3 and
                b[21] <= 7 and b[22] <= 5 and 1 <= b[23] <= 200 and 1 <= b[24] <= 3 and
                1 <= speed <= 1000 and b[27] <= 2 and b[28] <= 100 and b[29] <= 1 and
                params <= 128 and globals_ <= 32):
            raise ValueError('invalid session settings')
        if params <= 111 and b[258:260] == b'FX':
            original = struct.unpack_from('<9h', b, 261)
            if (b[260] > 32 or not 0 <= original[0] <= 8 or
                    any(not 0 <= value <= 127 for value in original[1:]) or
                    any(value != 0 and not 32 <= value <= 126 for value in b[279:291])):
                raise ValueError('invalid FX origin metadata')
    return data


def decode_name(data):
    if len(data) != 17 or 0 not in data:
        raise ValueError('bank name is not terminated')
    name = data.split(b'\0', 1)[0]
    if any(c < 32 or c > 126 for c in name):
        raise ValueError('invalid bank name')
    return name.decode('ascii')


def encode_origin(bank, name):
    validate_record(0, bank)
    raw_name = name.encode('ascii')
    if len(raw_name) > 16 or any(c < 32 or c > 126 for c in raw_name):
        raise ValueError('invalid bank name')
    body = b'CBO1\1\0' + struct.pack('<H', ORIGIN_SIZE) + raw_name.ljust(17, b'\0') + b'\0'*3 + bank[-4:]
    return body + struct.pack('<I', zlib.crc32(body))


def encode_slot(bank=None, name=''):
    if bank is None:
        bank = encode_bank([(0, 0, 0, 0, 0)]*27)
    validate_record(0, bank)
    raw_name = name.encode('ascii')
    if len(raw_name) > 16 or any(c < 32 or c > 126 for c in raw_name):
        raise ValueError('invalid bank name')
    body = b'CBUS' + bytes((1, int(bool(name)))) + struct.pack('<H', SLOT_SIZE) + raw_name.ljust(17, b'\0') + bank
    return body + struct.pack('<I', zlib.crc32(body))


def object_json(object_id, data):
    return {'id': object_id, 'size': len(data), 'crc': zlib.crc32(data),
            'data': base64.b64encode(data).decode('ascii')}


def parse_backup(document):
    if document.get('format') != FORMAT or document.get('version') != 1:
        raise ValueError('not a ChordBoy backup v1; use the 0.4 converter for old files')
    result = {}
    for obj in document.get('objects', []):
        object_id = obj['id']
        if object_id in result:
            raise ValueError('duplicate backup object')
        try:
            data = base64.b64decode(obj['data'], validate=True)
        except (ValueError, binascii.Error) as exc:
            raise ValueError('invalid base64') from exc
        if len(data) != obj['size'] or zlib.crc32(data) != obj['crc']:
            raise ValueError('backup size/CRC mismatch')
        if object_id not in OBJECT_SIZES:
            raise ValueError('unsupported backup object')
        result[object_id] = validate_record(object_id, data) if data else data
    if not result:
        raise ValueError('empty backup')
    return result


def frame(command, body, pack7):
    raw = bytes((0, 0x59, command)) + len(body).to_bytes(3, 'little') + body + bytes((~sum(body) & 255,))
    return b'\xf0' + pack7(raw) + b'\xf7'


class Transfer:
    def __init__(self, link, pack7, unpack7):
        self.link, self.pack7, self.unpack7 = link, pack7, unpack7

    def request(self, body):
        # Mutations are never retried automatically: a lost COMMIT ACK may mean success.
        if not self.link.send(frame(0x60, body, self.pack7)):
            raise ValueError('USB transfer send failed')
        end = time.monotonic()+3
        while time.monotonic() < end:
            pkt = self.link.read(end-time.monotonic())
            if pkt is None:
                break
            if pkt[:1] != b'\xf0' or pkt[-1:] != b'\xf7':
                continue
            raw = self.unpack7(pkt[1:-1])
            if len(raw) < 13 or raw[:3] != b'\0\x59\x61':
                continue
            n = int.from_bytes(raw[3:6], 'little')
            if len(raw) != n+7 or (~sum(raw[6:-1]) & 255) != raw[-1] or raw[7] != body[1]:
                raise ValueError('invalid USB backup reply')
            if raw[6]:
                raise ValueError(f'device refused backup operation (status {raw[6]}; release keys and wait quietly)')
            return raw[6:-1]
        raise ValueError('USB backup timeout; firmware may not support ChordBoy backup')

    def read(self, object_id):
        out = bytearray()
        total = None
        while total is None or len(out) < total:
            reply = self.request(bytes((0, object_id)) + struct.pack('<H', len(out)))
            size, offset = struct.unpack_from('<HH', reply, 2)
            if size not in (0, OBJECT_SIZES[object_id]) or offset != len(out) or (total is not None and size != total):
                raise ValueError('inconsistent object transfer')
            total = size
            if len(reply) != 6 + min(24, total-offset):
                raise ValueError('truncated object transfer')
            out.extend(reply[6:])
        return validate_record(object_id, bytes(out)) if out else b''

    def write(self, object_id, data):
        validate_record(object_id, data)
        self.request(bytes((1, object_id)) + struct.pack('<HI', len(data), zlib.crc32(data)))
        for offset in range(0, len(data), 24):
            self.request(bytes((2, object_id)) + struct.pack('<H', offset) + data[offset:offset+24])
        self.request(bytes((3, object_id)))

    def close(self):
        self.request(bytes((4, 0)))


def backup_device(dev, pack7, unpack7):
    transfer = Transfer(dev.link, pack7, unpack7)
    try:
        objects = []
        for i in OBJECT_SIZES:
            try:
                objects.append(object_json(i, transfer.read(i)))
            except ValueError as exc:
                if i not in OPTIONAL_OBJECTS or 'refused' not in str(exc):
                    raise
        return {'format': FORMAT, 'version': 1, 'firmware': dev.id.text, 'objects': objects}
    finally:
        transfer.close()


def restore_device(dev, document, pack7, unpack7):
    objects = parse_backup(document)  # validate the entire file before any device mutation
    transfer = Transfer(dev.link, pack7, unpack7)
    try:
        # Current keys first, session next, then origin: session restore may
        # read the old persisted origin; object 4 publishes the backup origin after the patch banks.
        for object_id, data in sorted(objects.items()):
            if data:
                transfer.write(object_id, data)
    finally:
        transfer.close()
