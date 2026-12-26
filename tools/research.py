#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the pacing, spatial or live closed-loop color experiment."""
import argparse
import json
from pathlib import Path
import socket
import time

from autolab import cv,np,locate,rectify,colors,target
from optics import MTF,edge_target,lamp_card
from warpu_qa import Client,Driver,Failure,PORT,private_ip,read_key


def optimize(measure):
    """Two passes with independent references, reversed order on confirmation."""
    rows=[]
    def get(mode):
        samples=np.array(measure(mode),float)
        if samples.ndim!=3 or samples.shape[1:]!=(55,3) or len(samples)<6 or not np.isfinite(samples).all():
            raise Failure('Need six complete samples per setting.')
        median=np.median(samples,axis=0)
        if np.percentile(abs(samples-median),95)>6:
            raise Failure('Camera unstable. Lock exposure, focus and white balance.')
        return median

    def phase(modes):
        ref=get('native')
        measured={mode:get(mode) for mode in modes}
        after=get('endref')
        drift=float(np.percentile(abs(after-ref),95))
        if drift>6 or (ref.max(0)-ref.min(0)).min()<120:
            raise Failure('Exposure drift or insufficient reference contrast.')
        reference=(ref+after)*.5
        scores={}
        for name,value in measured.items():
            error=abs(value-reference)
            scores[name]=dict(mae=float(error.mean()),p95=float(np.percentile(error,95)),
                extremes=float(np.concatenate((error[:4],error[-4:])).mean()))
        rows.append(dict(drift=drift,scores=scores))
        return scores,max(2.,drift)

    def gain(scores,mode,limit):
        a,b=scores['base'],scores[mode]
        return (a['mae']-b['mae']>limit and b['p95']<=a['p95'] and
                b['extremes']<=a['extremes']+limit)

    choices=['lim601','lim709','full601','full709']
    first,limit=phase(['base']+choices)
    winner=min(choices,key=lambda k:first[k]['mae'])
    check,threshold=phase([winner,'base'])
    ok=gain(first,winner,limit) and gain(check,winner,threshold)
    result=dict(passes=rows,candidate=winner,confirmed=bool(ok),selected=winner if ok else 'base')
    if ok:
        result['settings']=dict(video_matrix='bt'+winner[-3:],
            video_levels='limited' if winner.startswith('lim') else 'full')
    return result


def display(image,seconds):
    cv.imshow('WarpU',image)
    end=time.monotonic()+seconds
    while True:
        if cv.waitKey(1)==27:
            raise KeyboardInterrupt
        if time.monotonic()>=end:
            break


def consensus(primary,secondary):
    primary=dict(primary)
    primary['second_camera']=secondary
    if not secondary['confirmed'] or secondary['selected']!=primary['selected']:
        primary.update(selected='base',confirmed=False)
        primary.pop('settings',None)
    return primary


def run(driver,mode,camera,secondary=None):
    from lab_camera import open_camera
    cameras=[]
    try:
        if mode=='optimize':
            cameras.append(open_camera(camera))
            if secondary is not None:
                if secondary==camera:
                    raise Failure('Select different cameras')
                cameras.append(open_camera(secondary))
        if driver.ready()['ms']>460000:
            raise Failure('Open a fresh session.')
        cv.namedWindow('WarpU',cv.WINDOW_NORMAL)
        cv.setWindowProperty('WarpU',cv.WND_PROP_FULLSCREEN,cv.WINDOW_FULLSCREEN)
        chart=target()
        display(chart,.4)
        driver.profile='response'
        driver.ask('response')
        driver.ask('start')
        driver.wait(30,lambda s:s['screen']=='stream' and s.get('owned')==1 and
                    s.get('run')==driver.run and s.get('kbps')==3500 and
                    s.get('target_fps')==60 and s.get('fps',0)>0,'No active test.')
        def change(name):
            s=driver.ask(name)
            if s['screen']!='stream' or s.get('owned')!=1 or s.get('run')!=driver.run:
                raise Failure('Lost the test stream.')
        if mode=='cadence':
            frames=[target(event=i) for i in range(1,111)]
            display(frames[0],.5)
            change('cadence')
            display(frames[0],.75)
            deadline=time.perf_counter()
            for f in frames[1:]:
                deadline+=1/60
                display(f,0)
                time.sleep(max(0,deadline-time.perf_counter()))
                deadline=max(deadline,time.perf_counter()-.002)
            display(frames[-1],.6)
            result=dict(target_hz=60,ids=110)
        elif mode=='spatial':
            pattern=edge_target()
            display(pattern,.5)
            for name in MTF:
                change(name)
                display(pattern,3)
            result=dict(filters=MTF)
        else:
            recordings=[]
            def measure(name):
                change(name)
                t0=time.monotonic()
                groups=[[] for _ in cameras]
                while time.monotonic()-t0<6:
                    for cam,samples in zip(cameras,groups):
                        ok,image=cam.read()
                        if cv.waitKey(1)==27:
                            raise KeyboardInterrupt
                        if not ok or time.monotonic()-t0<.6 or len(samples)>=10:
                            continue
                        matches=[H for _,H,tag in locate(image) if tag==name]
                        if len(matches)==1:
                            samples.append(colors(rectify(image,matches[0])))
                    if all(len(g)==10 for g in groups):
                        break
                recordings.append((name,groups))
                return groups[0]
            result=optimize(measure)
            if secondary is not None:
                # Replay the same paired exposures. If the second camera would
                # choose another finalist there is no independent confirmation.
                other=iter(recordings)
                def replay(name):
                    actual,groups=next(other)
                    if actual!=name:
                        raise Failure('Camera candidates disagree')
                    return groups[1]
                try:
                    second=optimize(replay)
                except Failure as e:
                    second=dict(confirmed=False,selected='base',reason=str(e))
                result=consensus(result,second)
            change(result['selected'])
            display(chart,2)
        change('normal')
        driver.stop()
        return result
    finally:
        for cam in cameras:
            cam.release()
        cv.destroyAllWindows()
        driver.cleanup()


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('mode',choices=['cadence','spatial','optimize','lamp'])
    parser.add_argument('ip',nargs='?',type=private_ip)
    parser.add_argument('--camera',type=int,default=0)
    parser.add_argument('--out',default='WarpU-tuning.json',type=Path)
    opt=parser.parse_args()
    if opt.mode=='lamp':
        if not cv.imwrite('WarpU-lamp.png',lamp_card()):
            raise Failure('Could not write marker.')
    else:
        if not opt.ip:
            parser.error('Supply the Wii U LAN IP.')
        key=read_key(None)
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
            sock.connect((opt.ip,PORT))
            result=run(Driver(Client(sock,key),lambda r:None),opt.mode,opt.camera)
            if opt.mode=='optimize':
                opt.out.write_text(json.dumps(result,indent=2))
            print(result)
