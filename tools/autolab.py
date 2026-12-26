#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""WarpU optical lab. Only anonymized measurements leave the video decoder."""
import argparse
from collections import defaultdict
from itertools import product
import json
from pathlib import Path
import socket
import time

import av
import cv2 as cv
import numpy as np
from lab_target import BADGE, CELLS, CORNERS, DICT, MODES, FIELDS, FIELD_MODES, TAGS, target
from warpu_qa import Client, Driver, Failure, PORT, private_ip, read_key

FILTERS = ['point','linear','gated']
SIZE = (640,360)
DETECT = cv.aruco.ArucoDetector(DICT)
MODEL = np.float32(CORNERS)[:,None,:]+np.float32([[-48,-48],[48,-48],[48,48],[-48,48]])


def locate(image):
    """Fit 16 corners jointly. Reject hybrids of two identical boards."""
    gray = cv.cvtColor(image,cv.COLOR_BGR2GRAY)
    corners,ids,_ = DETECT.detectMarkers(gray)
    if ids is None:
        return []
    groups = [np.where(ids.ravel()==i)[0] for i in range(4)]
    if not all(1<=len(g)<=3 for g in groups):
        return []
    options = []
    for idx in product(*groups):
        pts = np.float32([corners[i][0] for i in idx])
        centers = pts.mean(1)
        if not cv.isContourConvex(centers) or cv.contourArea(centers)<35000:
            continue
        H,_ = cv.findHomography(MODEL.reshape(-1,2)/2,pts.reshape(-1,2))
        if H is None:
            continue
        err = cv.perspectiveTransform(MODEL.reshape(-1,1,2)/2,H).reshape(4,4,2)-pts
        rms = float(np.sqrt(np.mean(err**2)))
        scale = np.linalg.norm(pts[:,1]-pts[:,0],axis=1).mean()
        if rms>max(2,scale*.075):
            continue
        badge = cv.perspectiveTransform(np.float32([[BADGE]])/2,H)[0,0]
        codes = [int(i)-4 for i,p in zip(ids.ravel(),corners)
                 if 4<=i<4+len(TAGS) and np.linalg.norm(p.mean(1)[0]-badge)<scale*.4]
        mode = TAGS[codes[0]] if len(codes)==1 else None
        options.append((rms,idx,centers.mean(0),H,mode))
    found,used = [],set()
    for rms,idx,xy,H,mode in sorted(options,key=lambda o:o[0]):
        if not used.intersection(idx):
            used.update(idx)
            found.append((xy,H,mode))
    return sorted(found,key=lambda f:f[0][0])


def rectify(frame,H):
    return cv.warpPerspective(frame,H,SIZE,flags=cv.INTER_LINEAR|cv.WARP_INVERSE_MAP)


def event_id(board):
    # Complementary rows and parity reject rolling-shutter splits.
    a = board[128:232,:,1].reshape(104,10,64)[:,1:9,16:48]
    d = a[:28].mean((0,2))-a[-28:].mean((0,2))
    if min(abs(d))<65 or sum(d>0)%2:
        return None
    return sum(1<<i for i,v in enumerate(d[:7]) if v>0)


def colors(board):
    cells = board.reshape(6,60,10,64,3).transpose(0,2,1,3,4).reshape(60,60,64,3)
    return np.median(cells[CELLS,16:44,18:46,::-1],axis=(1,2))


def stats(values):
    return dict(zip(('median','p95','max'),map(float,np.percentile(values,[50,95,100]))))


class Capture:
    def __init__(self):
        self.samples = defaultdict(list)
        self.edges = [{},{}]
        self.prev = [None,None]
        self.frames = 0
        self.last = self.scan = -100.
        self.steps = []
        self.boards = []
        self.rejected = 0

    def edge(self,k,event,t,mode):
        prev = self.prev[k]
        if event is None:
            return
        # Require the preceding code immediately before each transition.
        # Reacquiring a lost marker half way through a code is not an edge.
        if not prev or prev[0]!=event:
            continuous = event%16==0 or (prev and prev[0]+1==event and t-prev[2]<.032)
            self.prev[k] = (event,t,t,continuous)
        else:
            if prev[3] and t-prev[1]<.021 and event not in self.edges[k]:
                self.edges[k][event] = (prev[1],mode)
            self.prev[k] = (event,prev[1],t,False)

    def add(self,t,frame):
        if self.frames:
            if t<=self.last:
                raise ValueError('Non-monotonic timestamps')
            self.steps.append(t-self.last)
        self.frames += 1
        self.last = t
        scanned = t-self.scan>=.10
        if scanned:
            self.boards = locate(frame)
            self.scan = t
        if not self.boards:
            self.rejected += 1
            self.prev = [None,None]
            return
        if len(self.boards)!=2:
            self.prev = [None,None]
        if len(self.boards)==2:
            left,right = self.boards
            if (not left[2] and right[2] in FILTERS and
                    abs(left[0][1]-right[0][1])<frame.shape[0]*.12):
                for k,(_,H,mode) in enumerate(self.boards):
                    self.edge(k,event_id(rectify(frame,H)),t,mode)
            else:
                self.prev = [None,None]
        if scanned:
            tagged = [b for b in self.boards if b[2]]
            if len(tagged)==1:
                _,H,mode = tagged[0]
                board = rectify(frame,H)
                # The timing pattern has flat gray guard bands across the grid.
                if mode in FIELD_MODES or (np.std(board[81,70:570,1])>9 and event_id(board) is None):
                    self.samples[mode].append((t,colors(board)))

    def result(self):
        if not self.steps:
            raise ValueError('No video frames')
        step = float(np.median(self.steps))
        out = dict(frames=self.frames,no_target=self.rejected,frame_ms=step*1000,
                   gaps=sum(1 for s in self.steps if s>step*1.6),latency_ms={})
        if .003<=step<=.010 and out['gaps']<.01*self.frames:
            host,pad = self.edges
            for n,name in enumerate(FILTERS):
                delays = {}
                for i in range(16*n+1,16*n+13):
                    if not all(j in host and j in pad for j in (i-1,i)):
                        continue
                    d = pad[i][0]-host[i][0]
                    if (pad[i][1]==name and 0<=d<.30 and
                        all(.28<e[i][0]-e[i-1][0]<.75 for e in self.edges)):
                        delays[i] = round(d*1000,3)
                if len(delays)>=8:
                    out['latency_ms'][name] = dict(stats(list(delays.values())),events=delays)
        out['color'] = evaluate(self.samples)
        out['complete'] = (len(out['latency_ms'])==3 and out['color'].get('valid',False)
                           and len(out['color'].get('fields',{}))==len(FIELDS))
        return out


def evaluate(samples):
    stable = {}
    report = dict(valid=False,modes={})
    for name,rows in samples.items():
        # Discard both boundaries, including delayed desktop updates.
        interior = [v for t,v in rows if rows[0][0]+.35<t<rows[-1][0]-.2]
        if len(interior)>=5:
            rgb = np.median(interior,axis=0)
            noise = float(np.percentile(abs(np.array(interior)-rgb),95))
            if noise<=7:
                stable[name] = rgb
    missing = [m for m in MODES if m not in stable]
    if missing:
        return dict(report,missing=missing)
    ref = (stable['native']+stable['endref'])/2
    drift = abs(stable['native']-stable['endref'])
    report.update(drift_p95=float(np.percentile(drift,95)),reference_rgb=ref.tolist(),cells=CELLS)
    if report['drift_p95']>6 or (ref[CELLS.index(48)]-ref[0]).min()<120:
        return dict(report,error='Exposure drift or insufficient contrast')
    report['fields'] = {}
    for field in FIELDS:
        a,b = 'n'+field,'s'+field
        if a in stable and b in stable:
            local = stable[a]
            delta = stable[b]-local
            report['fields'][field] = dict(delta_rgb=delta.tolist(),
                native_rgb=local.tolist(),mae=float(abs(delta).mean()),
                spatial_p95=float(np.percentile(abs(delta-np.median(delta,axis=0)),95)),
                native_spread=float(np.percentile(abs(local-np.median(local,axis=0)),95)))
    for name in MODES[1:-1]:
        delta = stable[name]-ref
        err = abs(delta)
        report['modes'][name] = dict(mae=float(err.mean()),p95=float(np.percentile(err,95)),
            bias_rgb=delta.mean(0).tolist(),delta_rgb=delta.tolist(),
            shadow=float(delta[:4].mean()),highlight=float(delta[-4:].mean()))
    scores = report['modes']
    base = scores['base']
    best = min(MODES[5:9],key=lambda m:scores[m]['mae'])
    win = scores[best]
    threshold = max(2,report['drift_p95'])
    better = (base['mae']-win['mae']>threshold and win['p95']<=base['p95']
              and all(abs(win[k])<=abs(base[k])+threshold for k in ('shadow','highlight')))
    report.update(valid=True,recommendation=best if better else 'base')
    if better:
        report['candidate'] = dict(video_levels='limited' if best.startswith('lim') else 'full',
                                   video_matrix='bt'+best[-3:])
    return report


def run_trial(driver,show):
    try:
        s = driver.ready()
        if s['ms']>460000:
            raise Failure('Open a fresh session')
        driver.profile = 'response'
        driver.ask('response')
        driver.ask('start')
        driver.wait(30,lambda s:s['screen']=='stream' and s.get('owned')==1 and
                    s.get('run')==driver.run and s.get('kbps')==3500 and
                    s.get('target_fps')==60 and s.get('fps',0)>0,'No active 60 Hz trial')
        def change(mode):
            s = driver.ask(mode)
            if s['screen']!='stream' or s.get('owned')!=1 or s.get('run')!=driver.run:
                raise Failure('Lost the test stream')
        show(target(),3)
        for n,mode in enumerate(FILTERS):
            change(mode)
            for i in range(13):
                show(target(event=n*16+i),.68 if not i else .4+.035*(i%4))
        change('normal')
        show(target(),.7)
        for mode in MODES:
            change(mode)
            show(target(),2.1)
        for field in FIELDS:
            for prefix in ('n','s'):
                change(prefix+field)
                show(target(field=field),1.7)
        change('normal')
        driver.stop()
    finally:
        driver.cleanup()


def present(ip):
    key = read_key(None)
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        sock.connect((ip,PORT))
        driver = Driver(Client(sock,key),lambda r:None)
        title = 'WarpU | Esc to stop'
        cv.namedWindow(title,cv.WINDOW_NORMAL)
        cv.setWindowProperty(title,cv.WND_PROP_FULLSCREEN,cv.WINDOW_FULLSCREEN)
        def show(frame,duration):
            cv.imshow(title,frame)
            end = time.monotonic()+duration
            while time.monotonic()<end:
                if cv.waitKey(10)==27:
                    raise KeyboardInterrupt
        try:
            show(target(),1)
            run_trial(driver,show)
        finally:
            cv.destroyAllWindows()


def analyze(path):
    capture = Capture()
    with av.open(path) as src:
        stream = src.streams.video[0]
        stream.thread_type = 'AUTO'
        for frame in src.decode(stream):
            if frame.time is None:
                raise ValueError('Missing PTS')
            timestamp = float(frame.time)
            rotation = getattr(frame,"rotation",0)
            if frame.width>1920:
                frame = frame.reformat(width=1920,height=round(1920*frame.height/frame.width))
            pixels = frame.to_ndarray(format="bgr24")
            if rotation % 360 == 180:
                pixels = cv.rotate(pixels,cv.ROTATE_180)
            capture.add(timestamp,pixels)
    return capture.result()


def save(report,prefix):
    Path(prefix+'.json').write_text(json.dumps(report,indent=2,allow_nan=False))
    page = ['<!doctype html><meta charset=utf-8><title>WarpU Lab</title>',
            '<style>body{background:#102336;color:white;font:18px system-ui;max-width:880px;margin:auto;padding:2em}section{display:grid;grid-template-columns:repeat(10,1fr);gap:3px}span{padding:10px 0;text-align:center;border-radius:4px}b{color:#61e5e0}</style>',
            '<h1>WarpU · Optical Lab</h1>',
            f"Camera interval {report['frame_ms']:.2f} ms · {report['gaps']} gaps · {report['no_target']} frames without target",
            '<h2>Monitor → GamePad</h2>']
    if not report['complete']:
        page.append('<p>Partial capture. Check original 120/240 fps timestamps, four corners per display, monitor left and GamePad right at equal height. Missing data is excluded.</p>')
    for name in FILTERS:
        d = report['latency_ms'].get(name)
        page.append(f'<p><b>{name}</b> '+(f"{d['median']:.1f} ms median · {d['p95']:.1f} ms p95 · {len(d['events'])}/12 events" if d else 'Insufficient paired transitions')+'</p>')
    c = report['color']
    page.append('<h2>Stream minus native GamePad RGB</h2>')
    if not c['valid']:
        page.append('Rejected · '+c.get('error',', '.join(c.get('missing',[]))))
    else:
        page.append(f"<b>{c['recommendation']}</b> · reference drift p95 {c['drift_p95']:.1f} · mean absolute channel error per tile (0–255). Hover for signed RGB.")
        for field in FIELDS:
            if field not in c['fields']:
                page.append('<p>Missing field · '+field+'</p>')
        for key,val in c.get('candidate',{}).items():
            page.append(f'<pre>{key} = {val}</pre>')
        for name,d in {**c['modes'],**c['fields']}.items():
            if name in FIELDS:
                page.append(f"<h3>{name} field · MAE {d['mae']:.2f} · native spatial p95 {d['native_spread']:.1f} · differential spatial p95 {d['spatial_p95']:.1f}</h3><section>")
            else:
                page.append(f"<h3>{name} · MAE {d['mae']:.2f} · p95 {d['p95']:.1f} · dark {d['shadow']:+.1f} · light {d['highlight']:+.1f}</h3><section>")
            cells = dict(zip(CELLS,d['delta_rgb']))
            for i in range(60):
                if i not in cells:
                    page.append('<span>·</span>')
                    continue
                e = np.mean(np.abs(cells[i]))
                page.append(f'<span title="{cells[i]}" style="background:hsl({max(0,175-e*10)},68%,30%)">{e:.1f}</span>')
            page.append('</section>')
    Path(prefix+'.html').write_text(''.join(page),encoding='utf8')


if __name__=='__main__':
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest='cmd',required=True)
    sub.add_parser('run').add_argument('ip',type=private_ip)
    p = sub.add_parser('analyze')
    p.add_argument('movie',type=Path)
    p.add_argument('--out',default='WarpU-Lab')
    args = parser.parse_args()
    if args.cmd=='run':
        present(args.ip)
    else:
        report = analyze(args.movie)
        save(report,args.out)
        print(args.out+'.html', 'OK' if report['complete'] else 'Partial or rejected capture')
        raise SystemExit(0 if report['complete'] else 2)
