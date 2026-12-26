# SPDX-License-Identifier: GPL-3.0-or-later
import sys, tempfile, subprocess, json
from pathlib import Path
sys.path.insert(0,'tools')
from phone_delay import compare

for rate in (120,240):
    t=[i/rate for i in range(rate*10)]
    for lag in (-3,0,9,24):
        a,b=([220 if (i-delay)//rate%2 else 20 for i in range(len(t))] for delay in (0,lag))
        r=compare(t,a,b)
        assert abs(r['median_ms']-1000*lag/rate)<.001
    for times,values in ((t,[8]*len(t)),([i/30 for i in range(len(t))],b)):
        try: compare(times,a,values)
        except ValueError: pass
        else: raise AssertionError('bad input accepted')
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'offset.mkv'
    graph="nullsrc=s=128x64:r=240:d=10,geq=lum='20+190*mod(floor((N-12*gte(X,64))/240),2)':cb=128:cr=128"
    subprocess.run(['ffmpeg','-v','error','-f','lavfi','-i',graph,'-c:v','ffv1',str(f)],check=True)
    r=json.loads(subprocess.check_output([sys.executable,'tools/phone_delay.py',str(f),'--points','.25','.5','.75','.5']))
    assert r['median_ms']==50 and r['matched']==9,r
print('PASS synthetic 120/240 fps offsets, bad input rejection and 50 ms FFmpeg round trip')
