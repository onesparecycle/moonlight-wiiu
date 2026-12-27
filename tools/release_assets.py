#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a closed list of public assets from the verified SD packs."""
from pathlib import Path
from zipfile import ZipFile
from hashlib import sha256
import sys
import re
from package_sd import VERSION, STEM, APP, write_zip, check, check_rpx
from verify_wuhb import verify
from optics import cv, lamp_card

def stage(tag,out):
    check(re.fullmatch(r'warpu-rc[0-9]+\.[0-9]+\.[0-9]+',tag) and tag==STEM,'ref/version mismatch')
    guide=Path('docs/autolab.md').read_bytes()
    check(VERSION.encode() in guide,'update the lab guide')
    check(Path('docs/releases',tag+'.md').stat().st_size>100,'missing release notes')
    out.mkdir(parents=True,exist_ok=False)
    sd={}
    for mode,suffix in [('Aroma','wuhb'),('HBL','rpx')]:
        name=f'WarpU-{VERSION}-{mode}.zip'
        (out/name).write_bytes(Path(name).read_bytes())
        with ZipFile(out/name) as z:
            check(not z.testzip(),'CRC error')
            check(z.read('Desktop/docs/autolab.md')==guide,'guide mismatch')
            sd[suffix]=z.read(APP+STEM+'.'+suffix)
    check_rpx(sd['rpx'])
    raw=out/(tag+'.wuhb')
    raw.write_bytes(sd['wuhb'])
    check(Path('warpu.rpx').read_bytes()==sd['rpx'],'HBL mismatch')
    verify(raw,Path('warpu.rpx'))
    names='LICENSE CREDITS.md docs/qa.md docs/live.md docs/mac-ojd.md WarpU-Studio.cmd WarpU-Studio.command'.split()
    names+=['tools/'+x for x in 'studio.py field_lab.py field_report.py color_decision.py decoder_report.py lab_camera.py lab_worker.py ojd_compat.py ojd-0.9.3.patch autolab.py lab_target.py optics.py research.py input_lab.py warpu_live.py warpu_qa.py requirements-lab.txt'.split()]
    files={n:Path(n).read_bytes() for n in names}
    ok,png=cv.imencode('.png',lamp_card())
    check(ok,'lamp not generated')
    files.update({'START-HERE.md':guide,'WarpU-lamp.png':png.tobytes()})
    write_zip(out/f'WarpU-Optical-Lab-{VERSION}.zip',files)
    (out/'WarpU-lamp.png').write_bytes(png.tobytes())
    (out/f'WarpU-Lab-{VERSION}.md').write_bytes(guide)
    (out/'SHA256SUMS.txt').write_text(''.join(f'{sha256(p.read_bytes()).hexdigest()}  {p.name}\n' for p in sorted(out.iterdir())))

if __name__=='__main__':
    stage(sys.argv[1],Path(sys.argv[2]))
