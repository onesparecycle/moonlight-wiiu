#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build standalone companion bundles on a host with Go, Python and rsrc."""
from pathlib import Path
import hashlib, os, plistlib, shutil, struct, subprocess, sys, tempfile, zipfile

root = Path(__file__).resolve().parents[1]
src = root / 'helper'
out = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root / 'dist' / 'Setup'
out.mkdir(parents=True,exist_ok=True)
go = Path(subprocess.check_output(['go','env','GOROOT'], text=True).strip())
icon = (src / 'icon.png').read_bytes()
assert icon == (root / 'res/iconTex.png').read_bytes()
assert struct.unpack('>II',icon[16:24])==(128,128)
for p in (src/'presets').glob('*.conf'):
    assert p.read_bytes()==(root/'server/profiles'/p.name).read_bytes(), p.name
def build(kind,arch,dest):
    flags = '-s -w -buildid=' + (' -H windowsgui' if kind=='windows' else '')
    env = dict(os.environ,GOOS=kind,GOARCH=arch,CGO_ENABLED='0')
    subprocess.run(['go','build','-trimpath','-buildvcs=false','-ldflags='+flags,'-o',str(dest),'.'],cwd=temp,env=env,check=True)
    data = dest.read_bytes()
    assert data.startswith(b'MZ' if kind=='windows' else bytes.fromhex('cffaedfe'))
    assert str(root).encode() not in data
    print(hashlib.sha256(data).hexdigest(),dest.name)
def archive(host,entries):
    name = 'WarpU-Setup-RC3.5-'+host+'.zip'
    entries['LICENSE'] = (root/'LICENSE').read_bytes()
    entries['GO-LICENSE.txt'] = (go/'LICENSE').read_bytes()
    entries['START-HERE.txt'] = (src/'START-HERE.txt').read_bytes()
    for folder in ('helper','server','docs'):
        for p in (root/folder).rglob('*'):
            if p.is_file() and p.suffix in ('.md','.html','.png','.conf','.json','.go','.mod','.js','.css') and '__pycache__' not in p.parts:
                entries[p.relative_to(root).as_posix()]=p.read_bytes()
    for path in ('tools/inspect_logs.py','tools/lichii_apps.py','tools/build_setup.py','tools/preview_setup.py','helper/START-HERE.txt','src/wiiu/dsu_pad.c','tests/dsu_pad/README.md','res/iconTex.png','tests/helper/browser.py','CREDITS.md'):
        entries[path]=(root/path).read_bytes()
    entries['SHA256SUMS']=''.join(f'{hashlib.sha256(v).hexdigest()}  {k}\n' for k,v in sorted(entries.items())).encode()
    with zipfile.ZipFile(out/name,'w') as z:
        for path,data in sorted(entries.items()):
            info=zipfile.ZipInfo(path,(2026,12,23,0,0,0))
            info.create_system=3
            info.external_attr=(0o100755 if '/MacOS/' in path or path.endswith('.exe') else 0o100644)<<16
            z.writestr(info,data,compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(out/name) as z:
        assert not z.testzip()
        if 'Mac' in host:
            assert z.getinfo('WarpU Setup.app/Contents/MacOS/WarpU-Setup').external_attr >>16 & 0o111
    print(name)
with tempfile.TemporaryDirectory() as d:
    temp=Path(d)/'helper'
    shutil.copytree(src,temp,ignore=shutil.ignore_patterns('*.syso','.git','*.exe','*.app'))
    (temp/'icon.ico').write_bytes(struct.pack('<HHHBBBBHHII',0,1,1,128,128,0,0,1,32,len(icon),22)+icon)
    (temp/'app.manifest').write_text('''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<assemblyIdentity version="3.5.0.0" name="WarpU.Setup" type="win32" processorArchitecture="amd64"/>
<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
<requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo>
</assembly>''')
    subprocess.run(['rsrc','-arch','amd64','-ico','icon.ico','-manifest','app.manifest','-o','setup_windows_amd64.syso'],cwd=temp,check=True)
    win=temp.parent/'WarpU-Setup.exe'
    mac=temp.parent/'WarpU-Setup'
    build('windows','amd64',win)
    build('darwin','arm64',mac)
    assert b'asInvoker' in win.read_bytes()
    plist=dict(CFBundleName='WarpU Setup',CFBundleDisplayName='WarpU Setup',CFBundleIdentifier='io.github.onesparecycle.warpu.setup',
               CFBundleExecutable='WarpU-Setup',CFBundlePackageType='APPL',CFBundleShortVersionString='3.5',CFBundleVersion='35',
               CFBundleIconFile='WarpU.icns',LSMinimumSystemVersion='15.0',LSUIElement=True,NSHighResolutionCapable=True)
    icns=b'icns'+struct.pack('>I',len(icon)+16)+b'ic07'+struct.pack('>I',len(icon)+8)+icon
    app='WarpU Setup.app/Contents/'
    archive('Mac-arm64',{app+'Info.plist':plistlib.dumps(plist),app+'Resources/WarpU.icns':icns,app+'MacOS/WarpU-Setup':mac.read_bytes()})
    archive('Windows-x64',{'WarpU-Setup.exe':win.read_bytes()})
