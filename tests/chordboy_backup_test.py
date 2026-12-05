#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ChordBoy contributors
import base64
import copy
import importlib.util
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import chordboy_backup as cb
import convert_chordboy04_backup as convert
import fm1_install as install


class FakeLink:
    def __init__(self, objects=None):
        self.objects = dict(objects or {})
        self.replies = []
        self.closed = False
        self.writes = 0
        self.staged = bytearray()
        self.bad_crc = False
        self.busy = False
        self.refuse = set()
        self.commands = []

    def drain(self):
        self.replies.clear()

    def close(self):
        self.closed = True

    def read(self, timeout):
        return self.replies.pop(0) if self.replies else None

    def send(self, pkt):
        if pkt == install.HS_QUERY:
            self.replies.append(cb.frame(0x11, b'FM-1_938'.ljust(27, b'\0'), install.pack7))
            return True
        raw = install.unpack7(pkt[1:-1])
        assert raw[:3] == b'\0\x59\x60' and int.from_bytes(raw[3:6], 'little')+7 == len(raw)
        assert (~sum(raw[6:-1]) & 255) == raw[-1]
        body = raw[6:-1]
        op, object_id = body[:2]
        self.commands.append((op, object_id))
        reply = bytearray((0, object_id, 0, 0, 0, 0))
        if self.busy and op == 3:
            reply[0] = 3
        elif object_id in self.refuse:
            reply[0] = 1
        elif op == 0:
            data = self.objects.get(object_id, b'')
            offset = int.from_bytes(body[2:4], 'little')
            reply[2:6] = struct.pack('<HH', len(data), offset)
            reply.extend(data[offset:offset+24])
        elif op == 1:
            self.length, self.crc = struct.unpack_from('<HI', body, 2)
            self.staged.clear()
        elif op == 2:
            assert int.from_bytes(body[2:4], 'little') == len(self.staged)
            self.staged.extend(body[4:])
        elif op == 3:
            assert len(self.staged) == self.length and zlib.crc32(self.staged) == self.crc
            self.objects[object_id] = cb.validate_record(object_id, bytes(self.staged))
            self.writes += 1
        elif op != 4:
            raise AssertionError('unknown command')
        pkt = cb.frame(0x61, reply, install.pack7)
        if self.bad_crc:
            raw = bytearray(install.unpack7(pkt[1:-1])); raw[-1] ^= 1
            pkt = b'\xf0' + install.pack7(raw) + b'\xf7'
        self.replies.append(pkt)
        return True


class FakeBackend:
    def __init__(self, link): self.link = link
    def input_names(self): return ['ChordBoy FM-1']
    def output_names(self): return ['ChordBoy FM-1']
    def open(self, *args): self.link.closed = False; return self.link


class BackupTests(unittest.TestCase):
    def setUp(self):
        self.pads = [(k % 16, k % 7-3, k % 4, k % 5, k % 8) for k in range(27)]
        self.bank = cb.encode_bank(self.pads)
        self.document = {'format': cb.FORMAT, 'version': 1, 'objects': [cb.object_json(0, self.bank)]}

    def test_record_and_archive_validation(self):
        self.assertEqual(cb.parse_backup(self.document)[0], self.bank)
        for mutation in ('crc', 'size', 'id', 'data'):
            broken = copy.deepcopy(self.document)
            broken['objects'][0][mutation] = {'crc': 0, 'size': 1, 'id': 99, 'data': '!?'}[mutation]
            with self.assertRaises(ValueError): cb.parse_backup(broken)
        broken = copy.deepcopy(self.document); broken['objects'] *= 2
        with self.assertRaises(ValueError): cb.parse_backup(broken)
        data = bytearray(self.bank); data[8] = 16
        data[-4:] = struct.pack('<I', zlib.crc32(data[:-4]))
        with self.assertRaises(ValueError): cb.validate_record(0, bytes(data))

    def test_wire_round_trip_and_cli(self):
        link = FakeLink({0: self.bank})
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp)/'backup.json'
            self.assertEqual(install.main(['--backup', str(target)], FakeBackend(link), io.StringIO()), 0)
            self.assertTrue(link.closed)
            doc = json.loads(target.read_text())
            self.assertEqual(cb.parse_backup(doc)[0], self.bank)
            link.objects.clear()
            self.assertEqual(install.main(['--restore', str(target), '--yes'], FakeBackend(link), io.StringIO()), 0)
            self.assertEqual(link.objects[0], self.bank)
            self.assertEqual(link.writes, 1)
            # Refuse to clobber an existing host backup.
            with unittest.mock.patch('sys.stderr', io.StringIO()):
                self.assertEqual(install.main(['--backup', str(target)], FakeBackend(link), io.StringIO()), 2)
            self.assertEqual(json.loads(target.read_text()), doc)

    def test_all_slots_origin_and_empty_restore(self):
        origin = bytearray(b'CBO1\1\0\x24\0'+b'AUTUMN LEAVES'.ljust(17,b'\0')+b'\0'*3+self.bank[-4:])
        origin.extend(struct.pack('<I',zlib.crc32(origin)))
        records = {0:self.bank, 4:bytes(origin)}
        records.update({i:cb.encode_slot(self.bank,f'USER {i-15:02d}') if i%2 else cb.encode_slot() for i in range(16,32)})
        records[16]=cb.encode_slot(self.bank,'MY 0.4 KEYS')
        link=FakeLink(records)
        dev=install.Device(link,install.Identity('FM-1_938','FM-1',938),'fake')
        document=cb.backup_device(dev,install.pack7,install.unpack7)
        self.assertEqual(cb.parse_backup(document),{**records,1:b'',2:b'',3:b'',5:b'',6:b''})
        link.objects={i:cb.encode_slot(self.bank,'OCCUPIED') for i in range(16,32)}
        cb.restore_device(dev,document,install.pack7,install.unpack7)
        for i,data in records.items(): self.assertEqual(link.objects[i],data)
        self.assertEqual(link.writes,18)
        for i in (4,16,31):
            broken=copy.deepcopy(document);obj=next(o for o in broken['objects'] if o['id']==i)
            raw=bytearray(base64.b64decode(obj['data']));raw[8]^=1
            obj.update(cb.object_json(i,raw));link.commands.clear()
            with self.assertRaises(ValueError):cb.restore_device(dev,broken,install.pack7,install.unpack7)
            self.assertFalse(link.commands)
        bad=bytearray(cb.encode_slot(self.bank,'USER 01'));bad[5]=0;bad[-4:]=struct.pack('<I',zlib.crc32(bad[:-4]))
        with self.assertRaises(ValueError):cb.validate_record(16,bad)
        self.assertEqual(cb.decode_name(cb.parse_backup(convert.convert({'format':'felucca-backup','version':1,'firmware':'ChordBoy 0.4.3','objects':[cb.object_json(23,b'CBK1\1\0\x90\0'+self.bank[8:143]+b'\0')]}))[16][8:25]),'MY 0.4 KEYS')

    def test_invalid_file_never_writes_and_no_commit_retry(self):
        link = FakeLink()
        dev = install.Device(link, install.Identity('FM-1_938', 'FM-1', 938), 'fake')
        broken = copy.deepcopy(self.document); broken['objects'][0]['crc'] ^= 1
        with self.assertRaises(ValueError): cb.restore_device(dev, broken, install.pack7, install.unpack7)
        self.assertFalse(link.commands)
        link.busy = True
        with self.assertRaisesRegex(ValueError, 'status 3'):
            cb.restore_device(dev, self.document, install.pack7, install.unpack7)
        self.assertEqual(link.commands.count((3, 0)), 1)
        self.assertEqual(link.writes, 0)
        link = FakeLink({0: self.bank}); link.bad_crc = True
        with self.assertRaisesRegex(ValueError, 'invalid USB'):
            cb.Transfer(link, install.pack7, install.unpack7).read(0)

    def test_user_patch_banks_cli_round_trip(self):
        bank = bytearray(struct.pack('<IHH', 0x31425055, 192, 16) + bytes(16*192))
        for k in range(16):
            offset = 8+k*192
            bank[offset:offset+4] = bytes((0xA5, 4, 0, 111))
            bank[offset+4:offset+16] = f'PAD {k+1}'.encode().ljust(12, b'\0')
            bank[offset+16:offset+16+111] = bytes((i+k) % 192 for i in range(111))
        second = bytearray(bank); second[8+16+105] = 127
        link = FakeLink({0: self.bank, 2: bytes(bank), 3: bytes(second)})
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp)/'with-user-patches.json'
            self.assertEqual(install.main(['--backup', str(target)], FakeBackend(link), io.StringIO()), 0)
            document = json.loads(target.read_text())
            self.assertEqual(cb.parse_backup(document)[2], bank)
            self.assertEqual(cb.parse_backup(document)[3], second)
            link.objects.clear()
            self.assertEqual(install.main(['--restore', str(target), '--yes'], FakeBackend(link), io.StringIO()), 0)
            self.assertEqual(link.objects[2], bank)
            self.assertEqual(link.objects[3], second)
            self.assertEqual(link.writes, 3)
            broken = bytearray(bank); broken[4] = 191
            document['objects'].append(cb.object_json(2, bytes(broken)))
            link.commands.clear()
            with self.assertRaises(ValueError): cb.restore_device(install.Device(link, install.Identity('FM-1_938', 'FM-1', 938), 'fake'), document, install.pack7, install.unpack7)
            self.assertFalse(link.commands)
        # A damaged slot is retained in the unchanged bank format; firmware skips
        # it independently, so backup does not discard healthy neighbours.
        bank[8+192+1] = 255
        self.assertEqual(cb.validate_record(2, bytes(bank)), bank)

    def seq_store(self):
        body = bytearray(b'CBSQ\1\0' + struct.pack('<H', cb.SEQ_STORE_SIZE))
        for r in range(cb.SEQ_RECORDS):
            steps = [0xFE] * cb.SEQ_STEPS
            steps[0], steps[1] = r % 27, 0xFF
            body.extend(bytes((16, 2)) + bytes(steps))
        return bytes(body) + struct.pack('<I', zlib.crc32(body))

    def test_sequences_and_patchboy_session(self):
        seq = self.seq_store()
        self.assertEqual(len(seq), cb.SEQ_STORE_SIZE)
        self.assertEqual(cb.validate_record(5, seq), seq)
        for offset, value in ((8, 0), (8, 65), (9, 3), (10, 27)):
            bad = bytearray(seq); bad[offset] = value
            bad[-4:] = struct.pack('<I', zlib.crc32(bad[:-4]))
            with self.assertRaises(ValueError): cb.validate_record(5, bytes(bad))
        link = FakeLink({0: self.bank, 5: seq})
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp)/'backup.json'
            self.assertEqual(install.main(['--backup', str(target)], FakeBackend(link), io.StringIO()), 0)
            self.assertEqual(cb.parse_backup(json.loads(target.read_text()))[5], seq)
            link.objects.clear()
            self.assertEqual(install.main(['--restore', str(target), '--yes'], FakeBackend(link), io.StringIO()), 0)
            self.assertEqual(link.objects[5], seq)
            # Firmware without the sequencer refuses object 5; the backup still completes.
            old = FakeLink({0: self.bank}); old.refuse = {5}
            target2 = Path(tmp)/'old.json'
            self.assertEqual(install.main(['--backup', str(target2)], FakeBackend(old), io.StringIO()), 0)
            self.assertNotIn(5, cb.parse_backup(json.loads(target2.read_text())))
            # A refusal of a required object still fails.
            old.refuse = {0}
            with unittest.mock.patch('sys.stderr', io.StringIO()):
                self.assertNotEqual(install.main(['--backup', str(Path(tmp)/'fail.json')], FakeBackend(old), io.StringIO()), 0)
        # MIDI Out PATCHBOY (2) is a valid session; 3 is not.
        session = bytearray(cb.SESSION_SIZE)
        session[0:8] = b'CBS1\1\0' + struct.pack('<H', cb.SESSION_SIZE)
        session[9], session[11], session[12], session[14] = 100, 16, 2, 1
        struct.pack_into('<HH', session, 16, 120, 400)
        session[21:25] = bytes((2, 0, 70, 1)); struct.pack_into('<H', session, 25, 40)
        session[-4:] = struct.pack('<I', zlib.crc32(session[:-4]))
        self.assertEqual(cb.validate_record(1, bytes(session)), bytes(session))
        session[12] = 3; session[-4:] = struct.pack('<I', zlib.crc32(session[:-4]))
        self.assertEqual(cb.validate_record(1, bytes(session)), bytes(session))  # MATRIX
        session[12] = 4; session[-4:] = struct.pack('<I', zlib.crc32(session[:-4]))
        with self.assertRaises(ValueError): cb.validate_record(1, bytes(session))

    def test_routing_object(self):
        body = bytearray(b'CBRT\1\0' + struct.pack('<H', cb.ROUTE_SIZE))
        for d in range(cb.ROUTE_COUNT):
            body.extend(bytes((d, 1 << d)))
        route = bytes(body) + struct.pack('<I', zlib.crc32(body))
        self.assertEqual(len(route), cb.ROUTE_SIZE)
        self.assertEqual(cb.validate_record(6, route), route)
        bad = bytearray(route); bad[8] = 16; bad[-4:] = struct.pack('<I', zlib.crc32(bad[:-4]))
        with self.assertRaises(ValueError): cb.validate_record(6, bytes(bad))
        link = FakeLink({0: self.bank, 6: route})
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp)/'backup.json'
            self.assertEqual(install.main(['--backup', str(target)], FakeBackend(link), io.StringIO()), 0)
            self.assertEqual(cb.parse_backup(json.loads(target.read_text()))[6], route)
            link.objects.clear()
            self.assertEqual(install.main(['--restore', str(target), '--yes'], FakeBackend(link), io.StringIO()), 0)
            self.assertEqual(link.objects[6], route)
            old = FakeLink({0: self.bank}); old.refuse = {5, 6}
            target2 = Path(tmp)/'old.json'
            self.assertEqual(install.main(['--backup', str(target2)], FakeBackend(old), io.StringIO()), 0)
            self.assertNotIn(6, cb.parse_backup(json.loads(target2.read_text())))

    def test_converter_synthetic_signed_octaves_all_styles(self):
        legacy = b'CBK1\1\0\x90\0' + b''.join(bytes((m, o & 255, s, i, v)) for m, o, s, i, v in self.pads) + b'\0'
        obj = cb.object_json(23, legacy)
        doc = {'format': 'felucca-backup', 'version': 1, 'firmware': 'ChordBoy 0.4.3', 'objects': [obj]}
        converted = convert.convert(doc)
        self.assertEqual(cb.parse_backup(converted)[0], self.bank)
        self.assertEqual(cb.parse_backup(converted)[4], cb.encode_origin(self.bank, 'MY 0.4 KEYS'))
        self.assertIn('cannot uniquely', converted['migration']['unconfirmed'])
        doc['objects'][0]['crc'] ^= 1
        with self.assertRaises(ValueError): convert.convert(doc)

    def test_real_backup_data(self):
        files = sorted((Path.home()/'fm1-backups/task-2436').glob('*.json'))
        if not files: self.skipTest('real data-only backups unavailable on this host')
        checked = 0
        for path in files:
            document = json.loads(path.read_text())
            converted = convert.convert(document)
            bank = cb.parse_backup(converted)[0]
            legacy = base64.b64decode(next(o for o in document['objects'] if o['id'] == 23)['data'])
            self.assertEqual(bank[8:143], legacy[8:143])
            expected = [(0, 0, 0, 0, 0)]*27
            if '0.3.1-before' in path.name or '0.4-after-install' in path.name:
                expected[9] = (0, 0, 0, 1, 0)
            else:
                expected[7] = (0, 0, 1, 0, 0)
                expected[9] = (3, 0, 1, 1, 0)
                expected[16] = (3, 0, 0, 0, 0)
                if 'before-0.4.3' in path.name or '0.4.3-after' in path.name:
                    expected[12] = (6, 0, 1, 1, 0)
            self.assertEqual(bank, cb.encode_bank(expected), path.name)
            checked += 1
        print(f'Converted and independently checked {checked} real data-only backup JSON files')


if __name__ == '__main__':
    import unittest.mock
    unittest.main()
