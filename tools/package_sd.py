#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a pair of reproducible SD kits from a clean Git checkout."""
from datetime import datetime
import hashlib
from io import BytesIO
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import xml.etree.ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from verify_wuhb import check, verify

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / 'src/wiiu/wiiu.h').read_text()
VERSION = re.search(r'^#define VERSION_STRING "(RC[0-9.]+)"$', HEADER, re.M)[1]
STEM = 'warpu-' + VERSION.lower()
APP = 'wiiu/apps/warpu/'


def check_card(xml, icon):
    app = ET.fromstring(xml)
    check(app.tag == 'app' and app.get('version') == '1', 'expected HBL metadata')
    check(app.findtext('name') == 'WarpU' and app.findtext('version') == VERSION, 'wrong HBL build')
    for field in ('coder', 'short_description', 'long_description'):
        check(app.findtext(field, '').strip(), 'missing ' + field)
    stamp = app.findtext('release_date', '')
    check(len(stamp) == 14, 'bad HBL date')
    datetime.strptime(stamp, '%Y%m%d%H%M%S')
    check(icon.startswith(b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR') and len(icon) >= 33, 'missing PNG header')
    check(struct.unpack_from('>2I', icon, 16) == (256, 96), 'wrong HBL icon size')


def check_rpx(rpx):
    check(len(rpx) >= 52 and rpx[:9] == b'\x7fELF\x01\x02\x01\xca\xfe' and
          rpx[16:20] == b'\xfe\x01\x00\x14', 'expected Wii U PowerPC RPX')


def layout(mode):
    names = {'Aroma': (STEM + '.wuhb',), 'HBL': (STEM + '.rpx', 'icon.png', 'meta.xml')}
    return names[mode] + ('warpu.conf.example',)


def payload(stage, mode):
    # Old builds, saved profiles and identity files may be present in dist/.
    # Never enumerate this folder, even when it looks like a fresh build.
    return {APP + name: (stage / APP / name).read_bytes() for name in layout(mode)}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def write_zip(path, files):
    sums = ''.join(f'{digest(data)}  {name}\n' for name, data in sorted(files.items()))
    # Fixed ZIP metadata keeps timestamps, permissions and machine paths out.
    with ZipFile(path, 'w') as archive:
        for name, data in sorted({**files, 'SHA256SUMS': sums.encode()}.items()):
            info = ZipInfo(name)
            info.create_system = 3
            info.external_attr = (0o100755 if name.endswith(('.sh','.command')) else 0o100644) << 16
            archive.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=7)
    with ZipFile(path) as archive:
        check(archive.testzip() is None, 'ZIP CRC')
        check(archive.read('SHA256SUMS') == sums.encode(), 'manifest')
        for name, data in files.items():
            check(archive.read(name) == data, name)


def sources():
    # Use a commit snapshot. Do not copy the checkout or local build folders.
    subprocess.run(['git', 'diff', '--quiet', 'HEAD', '--'], cwd=ROOT, check=True)
    raw = subprocess.check_output(['git', 'archive', '--format=tar', 'HEAD', '--', '.',
                                   ':(exclude)releases', ':(exclude).github'], cwd=ROOT)
    files = {}
    with tarfile.open(fileobj=BytesIO(raw)) as tar:
        for member in tar:
            if member.isdir():
                continue
            path = Path(member.name)
            check(member.isfile() and not path.is_absolute() and '..' not in path.parts, member.name)
            check(not set(path.parts).intersection({'keys','logs','runtime','.git'}) and
                  path.suffix not in ('.wuhb','.rpx','.pem','.zip'), member.name)
            files['Desktop/' + member.name] = tar.extractfile(member).read()
    check({'Desktop/LICENSE','Desktop/CREDITS.md','Desktop/Makefile','Desktop/src/main.c'}
          <= files.keys(), 'source incomplete')
    return files


def main():
    source = sources()
    wuhb, rpx = ROOT/'warpu.wuhb', ROOT/'warpu.rpx'
    meta = verify(wuhb, rpx)
    check(('longname=WarpU | ' + VERSION).encode() in meta, 'wrong WUHB release')
    check_rpx(rpx.read_bytes())
    for mode, stage, binary in [('Aroma', 'dist', wuhb), ('HBL', 'dist-hbl', rpx)]:
        sd = payload(ROOT / stage, mode)
        for key in list(source):
            if re.fullmatch(r'Desktop/samples/decoder/[0-9]+p[0-9]+-c[01]s[124]r[13]\.wdb', key):
                sd[APP+'decoder/'+Path(key).name] = source[key]
        check(sd[APP + STEM + binary.suffix] == binary.read_bytes(), 'wrong executable')
        check(sd[APP + 'warpu.conf.example'] == source['Desktop/warpu.conf'], 'wrong config')
        if mode == 'HBL':
            for name in ('meta.xml', 'icon.png'):
                check(sd[APP + name] == source['Desktop/res/hbl/' + name], 'wrong ' + name)
            check_card(sd[APP+'meta.xml'], sd[APP+'icon.png'])
        output = ROOT / ('WarpU-' + VERSION + '-' + mode + '.zip')
        intro = source['Desktop/docs/sd-' + mode.lower() + '.txt']
        desktop = {k:v for k,v in source.items() if not k.startswith('Desktop/samples/decoder/')}
        write_zip(output, {**desktop, **sd, 'START-HERE.txt': intro})
        print(digest(output.read_bytes()), output.name)


if __name__ == '__main__':
    main()
