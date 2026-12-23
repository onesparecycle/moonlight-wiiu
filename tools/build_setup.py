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
profiles='macos.conf windows-amd.conf windows-intel.conf windows-nvidia.conf'
bundle_files={
    'helper': 'README.md START-HERE.txt config.go doctor.go doctor.js doctor_test.go downloads.go engine.go engine_test.go go.mod http_test.go icon.png main.go messages.go os_darwin.go os_other.go os_windows.go ui.css ui.html ui.js',
    'helper/presets':profiles,
    'server/profiles':profiles,
    'server':'README.md apps/lichii.json check-mac.html client/warpu-switch.conf client/warpu-wired.conf compare.html lichii-apps.md macos.md motion.html switch.md trial.md verification.md windows.md',
    'docs':'analysis.md computers.md doctor-host.md hardware.md relay.md telemetry.md',
    'tools':'inspect_logs.py lichii_apps.py build_setup.py preview_setup.py',
    'tests/helper':'browser.py doctor.py',
    '':'CREDITS.md tests/dsu_pad/README.md src/wiiu/dsu_pad.c res/iconTex.png',
}
for name in profiles.split():
    assert (src/'presets'/name).read_bytes()==(root/'server/profiles'/name).read_bytes(), name
def build(kind,arch,dest):
    flags = '-s -w -buildid=' + (' -H windowsgui' if kind=='windows' else '')
    env = dict(os.environ,GOOS=kind,GOARCH=arch,CGO_ENABLED='0')
    subprocess.run(['go','build','-trimpath','-buildvcs=false','-ldflags='+flags,'-o',str(dest),'.'],cwd=temp,env=env,check=True)
    data = dest.read_bytes()
    assert data.startswith(b'MZ' if kind=='windows' else bytes.fromhex('cffaedfe'))
    assert str(root).encode() not in data
    print(hashlib.sha256(data).hexdigest(),dest.name)
def archive(host,entries):
    name = 'WarpU-Setup-RC3.9-'+host+'.zip'
    entries['LICENSE'] = (root/'LICENSE').read_bytes()
    entries['GO-LICENSE.txt'] = (go/'LICENSE').read_bytes()
    entries['START-HERE.txt'] = (src/'START-HERE.txt').read_bytes()
    # Never sweep a development directory into a user-facing archive. Only
    # package the reviewed source, templates, docs and public test fixtures.
    for folder,files in bundle_files.items():
        for item in files.split():
            path=Path(folder)/item
            entries[path.as_posix()]=(root/path).read_bytes()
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
    for folder in ('helper','helper/presets'):
        location=Path(d)/folder
        location.mkdir()
        for filename in bundle_files[folder].split():
            shutil.copyfile(root/folder/filename,location/filename)
    (temp/'icon.ico').write_bytes(struct.pack('<HHHBBBBHHII',0,1,1,128,128,0,0,1,32,len(icon),22)+icon)
    (temp/'app.manifest').write_text('''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<assemblyIdentity version="3.9.0.0" name="WarpU.Setup" type="win32" processorArchitecture="amd64"/>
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
               CFBundleExecutable='WarpU-Setup',CFBundlePackageType='APPL',CFBundleShortVersionString='3.9',CFBundleVersion='39',
               CFBundleIconFile='WarpU.icns',LSMinimumSystemVersion='15.0',LSUIElement=True,NSHighResolutionCapable=True)
    icns=b'icns'+struct.pack('>I',len(icon)+16)+b'ic07'+struct.pack('>I',len(icon)+8)+icon
    app='WarpU Setup.app/Contents/'
    archive('Mac-arm64',{app+'Info.plist':plistlib.dumps(plist),app+'Resources/WarpU.icns':icns,app+'MacOS/WarpU-Setup':mac.read_bytes()})
    archive('Windows-x64',{'WarpU-Setup.exe':win.read_bytes()})
