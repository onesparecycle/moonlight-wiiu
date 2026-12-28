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

def field_assets(out):
    """Render a synthetic study with a fixed, empty camera list on CI."""
    import json
    import os
    import tempfile
    os.environ['QT_QPA_PLATFORM']='offscreen'
    from field_lab import execute
    from studio import Studio, W

    app=W.QApplication.instance() or W.QApplication([])
    window=Studio([])
    window.show()
    app.processEvents()
    check(window.grab().save(str(out/f'WarpU-Studio-{VERSION}.png')),'Studio preview failed')
    window.close()
    with tempfile.TemporaryDirectory() as tmp:
        prefix=Path(tmp)/'demo'
        check(execute({'mode':'demo','out':str(prefix)})=='OK','demo failed')
        report=json.loads(prefix.with_suffix('.json').read_text(encoding='utf8'))
        check(report['simulated'] and report['complete'] and not report['settings'],'invalid demo')
        (out/'WarpU-Field-Lab-Demo.html').write_bytes(prefix.with_suffix('.html').read_bytes())


def history_398(out):
    """Publish only the reviewed RC3.9.8 delta. Exclude prior history and local refs."""
    import subprocess
    import tempfile
    base='86eeede9bfc166308aa3c4ce78084e41a92918f5'
    def git(*args):
        return subprocess.check_output(['git',*args]).decode('utf8').strip()
    git('merge-base','--is-ancestor',base,'HEAD')
    identities=git('log','--format=%ae%n%ce',base+'..HEAD').splitlines()
    check(identities and all(i.endswith('@users.noreply.github.com') for i in identities),
          'unexpected commit email')
    with tempfile.TemporaryDirectory() as tmp:
        archive=Path(tmp)/'WarpU-RC3.9.8.bundle'
        git('bundle','create',str(archive),'HEAD','^'+base)
        git('bundle','verify',str(archive))
        check(git('bundle','list-heads',str(archive))==git('rev-parse','HEAD')+' HEAD','wrong commit')
        intro=f"""WarpU RC3.9.8 · Field Lab

This incremental Git bundle needs the Home RC3 client at {base}.
Run from a full clone of onesparecycle/moonlight-wiiu containing that commit.
Place the extracted bundle at the repository root.

    git bundle verify WarpU-RC3.9.8.bundle
    git fetch ./WarpU-RC3.9.8.bundle HEAD
    git log --oneline {base}..FETCH_HEAD

Expected revision {git('rev-parse','HEAD')}. For the complete source use the release source ZIP.
"""
        write_zip(out/f'WarpU-{VERSION}-Git.zip',{archive.name:archive.read_bytes(),
                  'README.md':intro.encode(),'RELEASE.md':Path('docs/releases/warpu-rc3.9.8.md').read_bytes()})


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
    field_assets(out)
    if VERSION=='RC3.9.8':
        history_398(out)
    (out/'SHA256SUMS.txt').write_text(''.join(f'{sha256(p.read_bytes()).hexdigest()}  {p.name}\n' for p in sorted(out.iterdir())))

if __name__=='__main__':
    stage(sys.argv[1],Path(sys.argv[2]))
