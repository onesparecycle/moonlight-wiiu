# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import tempfile,sys,subprocess,struct,shutil
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools'))
import decoder_report

with tempfile.TemporaryDirectory() as d:
    p=Path(d)
    shutil.copytree(root/'samples/decoder',p/'decoder')
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Werror','-I',root/'src/wiiu',Path(__file__).with_suffix('.c'),
                    '-o',p/'bench'],check=True)
    subprocess.run([p/'bench'],cwd=p,check=True,timeout=30)
    a=decoder_report.analyze(p/'decoder-001.csv')
    assert a['baseline_complete'] and len(a['cases'])==52
    assert a['cases'][0]['wall_fps']==100 and a['cases'][0]['execute_us']['p95']==9000
    assert a['cases'][0]['clip']=='360p30-c1s1r1'
    assert a['cases'][-1]['over_budget']==180
    assert (p/'decoder-005.csv').read_bytes()==b'keep'
    assert decoder_report.compare([p/f'decoder-{i:03}.csv' for i in (4,6,7)])['complete']
    assert len((p/'decoder-010.csv').read_text().splitlines())==1
    assert not (p/'decoder-011.csv').exists()
    assert not decoder_report.analyze(p/'decoder-002.csv')['baseline_complete']
    assert all(c['status']=='decode' for c in decoder_report.analyze(p/'decoder-003.csv')['cases'])
    subprocess.run([sys.executable,root/'tools/autolab.py','decoder',p/'decoder-001.csv'],cwd=p,check=True)
    assert '1080p60' in (p/'WarpU-Decoder.html').read_text()
    if shutil.which('ffmpeg'):
        for name in (p/'removed').glob('*.wdb'):
            raw=name.read_bytes()
            annex=bytearray()
            while raw:
                n=struct.unpack_from('>I',raw)[0]
                annex.extend(raw[4:n+4])
                raw=raw[n+4:]
            cmd=['ffmpeg','-v','error','-xerror','-f','h264','-i','-','-f','framecrc','-']
            lines=subprocess.check_output(cmd,input=annex).splitlines()
            assert len([line for line in lines if line.startswith(b'0,')])==60
print('Decoder lab mock, lifecycle, all clips and CSV reports passed')
