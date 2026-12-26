#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Measure display-to-display offset from an original high-speed recording.
No frames, paths, EXIF or other identifying metadata are written to the report.
"""
import argparse
import json
import math
from pathlib import Path
import statistics
import subprocess


def events(values, times):
    ordered = sorted(values)
    low, high = ordered[len(values)//10], ordered[9*len(values)//10]
    if high-low < 35:
        raise ValueError('Low contrast. Check both sample positions and exposure.')
    state = values[0] > (low+high)/2
    result = []
    for i in range(1,len(values)-1):
        # Require two stable samples beyond the midpoint with 5% hysteresis.
        threshold = low+(high-low)*(.45 if state else .55)
        if all((v > threshold) != state for v in values[i:i+2]):
            state = not state
            result.append((times[i], state))
    return result


def compare(times, host, pad):
    if len(times)<120 or len(host)!=len(times) or len(pad)!=len(times):
        raise ValueError('Incomplete recording or decoded frame count mismatch.')
    gaps = [b-a for a,b in zip(times,times[1:])]
    dt = statistics.median(gaps)
    if not (.0033 <= dt <= .0095) or min(gaps)<=0 or max(gaps)>2.5*dt:
        raise ValueError('Use an unmodified 120/240 fps original without large timing gaps.')
    a,b = events(host,times), events(pad,times)
    for series in (a,b):
        if any(q[0]-p[0] < .45 for p,q in zip(series,series[1:])):
            raise ValueError('Unexpected rapid changes. Check for reflections or flicker.')
    matches = []
    for t,state in a:
        candidates = [s for s,v in b if v==state and abs(s-t)<=.35]
        if len(candidates)==1:
            matches.append(round((candidates[0]-t)*1000,3))
    if len(matches)<6 or len(matches)<.8*max(len(a),len(b)):
        raise ValueError('Too few matched changes. Record the running pattern for 15–20 seconds.')
    return dict(metric='GamePad minus monitor, ms',frame_ms=round(dt*1000,3),
                host_edges=len(a),pad_edges=len(b),matched=len(matches),
                median_ms=round(statistics.median(matches),3),
                p95_ms=sorted(matches)[math.ceil(.95*len(matches))-1],samples_ms=matches)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('clip',type=Path)
    parser.add_argument('--points',nargs=4,type=float,required=True,metavar=('HOST_X','HOST_Y','PAD_X','PAD_Y'))
    args = parser.parse_args()
    x,y,u,v = args.points
    if not all(.02<=p<=.98 for p in args.points) or math.hypot(x-u,y-v)<.04:
        parser.error('Choose separate patch centers as fractions of the frame.')
    if abs(y-v)>.06:
        parser.error('Align the two patches horizontally to limit rolling shutter bias.')
    path=str(args.clip.resolve(strict=True))
    probe = ['ffprobe','-v','error','-select_streams','v:0','-show_entries',
             'frame=best_effort_timestamp_time','-of','json',path]
    frames=json.loads(subprocess.check_output(probe))['frames']
    times=[float(f['best_effort_timestamp_time']) for f in frames]
    if not times or len(times)>12000:
        parser.error('Use a short original clip, ideally 15–20 seconds.')
    def crop(a,b):
        return f'crop=16:16:iw*{a}-8:ih*{b}-8'
    graph=f'[0:v:0]split=2[a][b];[a]{crop(x,y)}[c];[b]{crop(u,v)}[d];[c][d]hstack,format=gray'
    data=subprocess.check_output(['ffmpeg','-v','error','-i',path,'-filter_complex',graph,
                                  '-an','-fps_mode','passthrough','-f','rawvideo','-'])
    def means(offset):
        return [sum(sum(data[i+j:i+j+16]) for j in range(offset,512,32))/256
                for i in range(0,len(data),512)]
    print(json.dumps(compare(times,means(0),means(16)),indent=2))


if __name__=='__main__':
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as err:
        raise SystemExit(str(err))
