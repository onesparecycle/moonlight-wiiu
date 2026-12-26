# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise controller, targets, camera compression, PTS and report together."""
import sys
import subprocess
import tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from autolab import *
from warpu_qa import Mock

class Console(Mock):
    def __init__(self):
        super().__init__()
        self.mode = None
    def request(self,name):
        if name in TAGS+['normal']:
            assert self.started is not None
            self.mode = name
            return super().request('status')
        return super().request(name)


def simulate(path):
    client = Console()
    driver = Driver(client,lambda r:None,client)
    src = np.float32([[0,0],[1279,0],[1279,719],[0,719]])
    dst = [np.float32(v) for v in (
        [[15,18],[520,35],[517,323],[24,314]],
        [[556,42],[1008,29],[1002,301],[569,308]])]
    def camera(frame,i):
        return cv.warpPerspective(frame,cv.getPerspectiveTransform(src,dst[i]),(1024,344))
    with av.open(str(path),'w') as movie:
        stream = movie.add_stream('libx264',rate=120)
        stream.width,stream.height = 1024,344
        stream.pix_fmt = 'yuv420p'
        stream.options = {'preset':'ultrafast','crf':'19'}
        index = 0
        prev = camera(target(),1)
        def show(frame,duration):
            nonlocal index,prev
            mode = client.mode
            if mode and mode!='normal':
                local = frame.copy()
                if not mode.startswith("n") and mode not in ('native','endref','lim709'):
                    local = cv.convertScaleAbs(local,alpha=.84,beta=16)
                from lab_target import tag
                tag(local,BADGE,4+TAGS.index(mode))
                left = camera(frame,0)
                right = camera(local,1)
                for j in range(round(120*duration)):
                    img = left+(prev if j<6 else right)
                    f = av.VideoFrame.from_ndarray(img,format='bgr24')
                    f.pts = index
                    index += 1
                    movie.mux(stream.encode(f))
                prev = right
            client.sleep(duration)
        run_trial(driver,show)
        movie.mux(stream.encode())
    assert client.started is None and client.preset is None


def test():
    assert subprocess.check_output([sys.executable,str(ROOT/'tools/lab_target.py')])==(ROOT/'src/wiiu/lab_target.h').read_bytes()
    assert locate(np.zeros((400,600,3),np.uint8))==[]
    c = Capture()
    for i in range(2):
        c.add(i/30,target())
    assert not c.result()['complete']
    rows = {m:[(i/10,colors(rectify(target(m),np.diag([2.,2.,1.])))) for i in range(15)] for m in MODES}
    assert evaluate(rows)['recommendation']=='base'
    rows['endref'] = [(t,v+15) for t,v in rows['native']]
    assert not evaluate(rows)['valid']
    dev = Console()
    try:
        run_trial(Driver(dev,lambda row:None,dev),lambda *_:sys.exit(1))
    except SystemExit:
        assert dev.started is None and dev.preset is None
    with tempfile.TemporaryDirectory() as td:
        path = Path(td)/'test.mov'
        simulate(path)
        r = analyze(path)
        print(r['latency_ms'],r['color'].get('missing'),r['color'].get('recommendation'),flush=True)
        assert r['complete'] and r['color']['recommendation']=='lim709'
        assert all(abs(d['median']-50)<.1 for d in r['latency_ms'].values())
        save(r,str(Path(td)/'report'))
        if len(sys.argv)>1:
            save(r,sys.argv[1])

if __name__=='__main__':
    test()
