# SPDX-License-Identifier: GPL-3.0-or-later
"""Deterministic camera sequences and optimizer regressions."""
from pathlib import Path
import sys
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from autolab import Capture,cv,target,np,save,colors
from optics import edge_target,lamp_card,MTF
from lab_target import tag,BADGE,TAGS
from research import optimize,Failure


def board(image,mode):
    image=image.copy()
    tag(image,BADGE,4+TAGS.index(mode))
    return cv.resize(image,(640,360))


def pacing():
    c=Capture()
    for i in range(1,111):
        left=cv.resize(target(event=i),(640,360))
        right=board(target(event=41 if i==42 else i),'cadence')
        frame=np.hstack([left,right])
        for j in range(4):
            c.add((i*4+j)/240,frame)
    r=c.result()
    assert r['complete'] and r['cadence']['missing_ids']==[42],r
    assert 41 in r['cadence']['longer_holds_ms']
    return r


def detail():
    c=Capture()
    for n,name in enumerate(MTF):
        b=board(cv.GaussianBlur(edge_target(),(25,25),1+n),name)
        for j in range(24):
            c.add((n*24+j)/10,b)
    r=c.result()
    assert r['complete'],r
    x=[r['spatial'][m]['mtf50_cyc_per_sample'] for m in MTF]
    assert x[0]>x[1]>x[2],x
    return r


def physical():
    c=Capture()
    for i in range(13):
        for j in range(100):
            if j in (0,2,8,20):
                local=i if j>=2 else max(0,i-1)
                b=target('physical',64+(i if j>=8 else max(0,i-1)))
                for k in range(4):
                    y=200+80*k
                    level=255*((local>>k)&1)
                    b[y:y+80,8:120]=level
                    b[y:y+80,1160:1272]=255-level
                f=np.zeros((360,960,3),np.uint8)
                f[:,:640]=cv.resize(b,(640,360))
                card=lamp_card()
                cv.circle(card,(480,160),45,255 if i and j<20 else 0,-1)
                f[100:260,640:]=cv.resize(card,(320,160))[:,:,None]
            c.add((100*i+j)/120,f)
    r=c.result()
    assert r['complete'] and r['input_marker_ms']['median']==50,r
    assert abs(r['lamp_ms']['median']-66.667)<.01,r
    return r


def closed_loop():
    data=colors(cv.resize(target(),(640,360)))
    calls=[]
    def measure(mode):
        calls.append(mode)
        ref=mode in ('native','endref')
        return [data+(0 if ref or mode=='full709' else 12)]*8
    assert optimize(measure)['selected']=='full709'
    assert calls[-4:]==['native','full709','base','endref']
    calls.clear()
    def transient(mode):
        x=measure(mode)
        if mode=='full709' and calls.count(mode)>1:
            return np.array(x)+20
        return x
    assert optimize(transient)['selected']=='base'
    try:
        optimize(lambda m:[data+10*(m=='endref')]*8)
    except Failure:
        pass
    else:
        raise AssertionError('drift accepted')


if __name__=='__main__':
    closed_loop()
    with tempfile.TemporaryDirectory() as td:
        for fn in (pacing,detail,physical):
            r=fn()
            save(r,str(Path(td)/fn.__name__))
            print(fn.__name__,'passed',flush=True)
