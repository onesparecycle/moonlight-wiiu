#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Packaging tests. No SDK, real SD card or private profiles needed."""
from pathlib import Path
import sys
import tempfile
import unittest
from zipfile import ZipFile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools'))
import package_sd as sd


class TestPackages(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.stage = Path(self.temp.name)
        self.icon = (root / 'res/hbl/icon.png').read_bytes()
        self.xml = (root / 'res/hbl/meta.xml').read_bytes()
        self.header = b'\x7fELF\x01\x02\x01\xca\xfe' + bytes(7) + b'\xfe\x01\x00\x14' + bytes(32)

    def test_metadata(self):
        sd.check_card(self.xml, self.icon)
        for xml, icon in [
            (self.xml.replace(b'<name>WarpU', b'<name>Old'), self.icon),
            (self.xml.replace(sd.VERSION.encode(), b'RC0'), self.icon),
            (self.xml.replace(b'<release_date>', b'<release_date>000'), self.icon),
            (self.xml, (root / 'res/iconTex.png').read_bytes()),
            (self.xml, b'not a png'),
        ]:
            with self.assertRaises(ValueError):
                sd.check_card(xml, icon)

    def test_reject_ordinary_elf_and_wrong_endian(self):
        sd.check_rpx(self.header)
        for pos in (0, 4, 5, 7, 8, 16, 17, 19):
            broken = bytearray(self.header)
            broken[pos] ^= 1
            with self.assertRaises(ValueError):
                sd.check_rpx(broken)

    def test_only_allowlisted_files_reach_sd(self):
        folder = self.stage / sd.APP
        folder.mkdir(parents=True)
        for name in ('warpu.conf', 'old.wuhb', 'old.rpx', 'keys/key.pem', 'logs/session.csv'):
            path = folder / name
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(b'private')
        for mode, expected in [('HBL', 4), ('Aroma', 2)]:
            selected = sd.layout(mode)
            self.assertEqual(len(selected), expected)
            self.assertIn('warpu.conf.example', selected)
            self.assertIn(sd.STEM + ('.rpx' if mode=='HBL' else '.wuhb'), selected)
            for name in selected:
                (folder / name).write_bytes(b'public')
            data = sd.payload(self.stage, mode)
            self.assertEqual(set(data.values()), {b'public'})
            self.assertEqual(set(data), {sd.APP + name for name in selected})
            a, b = self.stage/'a.zip', self.stage/'b.zip'
            sd.write_zip(a, data)
            sd.write_zip(b, data)
            self.assertEqual(a.read_bytes(), b.read_bytes())
            with ZipFile(a) as z:
                self.assertIsNone(z.testzip())
                self.assertEqual(set(z.namelist()), set(data) | {'SHA256SUMS'})
            (folder/'warpu.conf.example').unlink()
            with self.assertRaises(FileNotFoundError):
                sd.payload(self.stage, mode)


if __name__ == '__main__':
    unittest.main()
