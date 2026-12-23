# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline consistency checks against the versioned Windows and Apple silicon settings."""
import json
from pathlib import Path
import re

base = Path(__file__).resolve().parents[2]
server = base/'server'
expected = {
    'windows-nvidia': dict(capture='ddx',encoder='nvenc',nvenc_preset='1',nvenc_twopass='quarter_res',nvenc_vbv_increase='0'),
    'windows-amd': dict(capture='ddx',encoder='amdvce',amd_usage='ultralowlatency',amd_quality='balanced',amd_preanalysis='disabled',amd_rc='vbr_latency'),
    'windows-intel': dict(capture='ddx',encoder='quicksync',qsv_preset='medium',qsv_coder='auto'),
    'macos': dict(encoder='videotoolbox',vt_realtime='enabled',
                  controller='enabled',gamepad_driver='virtualhid',gamepad='xseries',stream_audio='enabled')
}
assert {p.stem for p in (server/'profiles').glob('*.conf')} == set(expected)
for name, options in expected.items():
    pairs = []
    for line in (server/'profiles'/(name+'.conf')).read_text().splitlines():
        if line.strip() and not line.startswith('#'):
            k,v = line.split('=')
            pairs.append((k.strip(),v.strip()))
    assert len(pairs)==len(options) and dict(pairs)==options, name
mac = (server/'macos.md').read_text()
fragment = (server/'profiles/macos.conf').read_text()
for version in ('v2026.1222.2918', 'v2026.1221.331.14'):
    assert version in fragment and version in mac and ('download/'+version+'/') in mac
assert 'clear Audio Sink' in mac and 'localaudio = true' in mac
apps = json.loads((server/'apps/lichii.json').read_text())
assert apps['env']=={} and len(apps['apps'])==1
app = apps['apps'][0]
guide = (server/'switch.md').read_text()
assert app['name']=='Switch - Lichii' and app['cmd'] in guide
assert app['cmd'].startswith('"'+app['working-dir']+'\\eden-cli.exe" --config "')
assert ' -f -g "' in app['cmd'] and app['elevated'] is False
assert '192.168.1.23:26760' in guide and 'max_x:853,max_y:479' in guide
for file in [base/'README.md',base/'CREDITS.md',*server.glob('*.md')]:
    content = file.read_text()
    if file.parent == base:
        assert 'Human-led, AI-assisted.' in content and '25 years' in content
    for link in re.findall(r'\]\(([^)#]+)',content):
        if link.startswith('https://'): continue
        if link.startswith('releases/') and not (base/'releases').exists():
            # The Desktop source snapshot omits all prebuilt releases.
            # Accept exactly the two downloads for this version.
            version = re.search(r'#define VERSION_STRING "(RC[0-9.]+)"',
                                (base/'src/wiiu/wiiu.h').read_text())[1]
            assert link in {f'releases/WarpU-{version}/warpu-{version.lower()}.wuhb',
                            f'releases/WarpU-{version}/WarpU-{version}-HBL.zip'}
            continue
        assert (file.parent/link).exists(), (file,link)
print('Four Sunshine fragments, Lichii JSON, DSU instructions and documentation links OK')
