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
    assert a['schema_version']==2
    assert all(c['first_output_at']==1 and c['lag_frames']==0 and c['pending_tail']==0
               and c['output_us']==c['prepare_us'] for c in a['cases'])
    assert a['cases'][0]['wall_fps']==100 and a['cases'][0]['execute_us']['p95']==9000
    assert a['cases'][0]['clip']=='360p30-c1s1r1'
    assert a['cases'][-1]['over_budget']==180
    assert (p/'decoder-005.csv').read_bytes()==b'keep'
    repeated=[p/f'decoder-{i:03}.csv' for i in (4,6,7)]
    result=decoder_report.compare(repeated)
    assert result['complete']
    assert all(c['first_output_at']==[2]*3 and c['max_lag_frames']==1 and c['pending_tail']==3
               and c['worst_output_p99_us']==(20006 if c['mode']=='decode' else 28006)
               for c in result['summary'])
    assert result['summary'][1]['over_budget']==0 and result['summary'][1]['output_over_budget']==540
    assert '28.01' in decoder_report.save_comparison(repeated,p/'compare').read_text()
    # Submission 61 returns the final warm-up surface. Submission 240 is pending.
    rows=repeated[0].read_text().splitlines()
    assert rows[1].endswith(',ok,61,60,20002,2,0')
    assert rows[180].endswith(',ok,240,239,20002,2,1')
    # Invalid IDs, timing underflow, unaccounted time and a fabricated tail.
    for line,column,value in [(1,11,62),(1,12,61),(1,13,9),(2,13,20001),(2,13,20003),
                              (1,14,3),(3,14,1),(4,15,1),(180,15,0)]:
        cells=rows[line].split(',')
        cells[column]=str(value)
        invalid=rows[:181]
        invalid[line]=','.join(cells)
        bad=p/'invalid.csv'
        bad.write_text('\n'.join(invalid))
        try:
            decoder_report.analyze(bad)
        except ValueError:
            pass
        else:
            raise AssertionError((line,column,value))
    assert len((p/'decoder-010.csv').read_text().splitlines())==1
    assert all(c['status']=='missing' and c['failed_at']==121
               for c in decoder_report.analyze(p/'decoder-011.csv')['cases'])
    assert not (p/'decoder-012.csv').exists()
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
