#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write a self-contained offline simulator with the corresponding C sources."""
from base64 import b64encode
from io import BytesIO
import json
from os.path import normpath
from pathlib import Path
import subprocess
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

dest = Path(sys.argv[1])
lib = Path(json.loads(subprocess.check_output([sys.argv[2], 'env']))['lib_dir'])
root = Path('simulator')
source = BytesIO()
with ZipFile(source,'w') as archive:
    def add(path, name):
        info = ZipInfo(name)
        info.create_system = 3
        info.external_attr = (0o100755 if path.suffix=='.sh' else 0o100644) << 16
        archive.writestr(info, path.read_bytes(), compress_type=ZIP_DEFLATED, compresslevel=8)

    # Include the exact implementation that produced this UI. Never recurse
    # through dist/, a local SD installation or a test session.
    files = {Path(p) for p in ['LICENSE', 'CREDITS.md', 'res/iconTex.png', 'tests/simulator/test.py',
                               'simulator/index.html', 'simulator/README.md', 'simulator/pack.py',
                               'simulator/build.sh', 'simulator/canvas.js', 'simulator/sd.js', 'simulator/ui.js']}
    for word in (dest/'sources.d').read_text(encoding="utf-8").split():
        if word.endswith(".o:") or word=="\\": continue
        path = Path(normpath(word))
        if path.parts[0] not in {"src", "libgamestream", "third_party", "simulator"}:
            raise ValueError(f"Outside the project {path}")
        files.add(path)
    files.update(Path("third_party/moonlight-common-c").glob("LICENSE*"))
    files.update(p for p in Path("notices").glob("*") if p.is_file())
    for path in sorted(files):
        if path.is_symlink(): raise ValueError(path)
        add(path,path.as_posix())
    for path in ['libc/musl/COPYRIGHT','libc/wasi/LICENSE','libc/wasi/LICENSE-APACHE',
                 'libc/wasi/LICENSE-MIT','libc/wasi/LICENSE-APACHE-LLVM',
                 'libc/wasi/libc-bottom-half/cloudlibc/LICENSE','libc/wasi/libc-top-half/musl/COPYRIGHT']:
        add(lib/path,'toolchain-notices/'+path)
    add(lib.parent/'LICENSE','toolchain-notices/Zig-LICENSE')

content=(root/'index.html').read_text(encoding='utf-8')
for slot,data in [('ICON',Path('res/iconTex.png').read_bytes()),('SOURCE',source.getvalue()),('WASM',(dest/'warpu.wasm').read_bytes())]:
    content=content.replace('@@'+slot+'@@',b64encode(data).decode())
for slot in ['canvas','sd','ui']:
    content=content.replace('@@'+slot.upper()+'@@',(root/(slot+'.js')).read_text(encoding='utf-8'))
assert '@@' not in content
(dest/'WarpU-Simulator.html').write_text(content,encoding='utf-8')
print(dest/'WarpU-Simulator.html')
