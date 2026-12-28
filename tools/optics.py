# SPDX-License-Identifier: GPL-3.0-or-later
"""Relative optical measurements in rectified 640 x 360 coordinates."""
from bisect import bisect_right
from collections import defaultdict
import cv2 as cv
import numpy as np
from lab_target import DICT,target

MTF = ['mtfpoint','mtfline','mtfgate']


def edge_target():
    b=target()
    b[120:600]=128
    y,x=np.indices((400,420))
    b[160:560,32:452]=np.where(x>210+.10*(y-200),225,30)[:,:,None]
    for j,w in enumerate((16,8,6,4)):
        x=np.arange(704)
        b[150+j*64:204+j*64,512:1216]=np.where(((x//w)%2)[:,None],
            [235,80,40],[25,65,215])
    for j,scale in enumerate((.47,.65,.85)):
        cv.putText(b,'WarpU 012345 RGB Aa',(525,450+54*j),cv.FONT_HERSHEY_SIMPLEX,
                   scale,(245,245,245),1,cv.LINE_AA)
    return b


def spatial(b):
    gray=cv.cvtColor(b,cv.COLOR_BGR2GRAY).astype(float)
    roi=gray[94:266,60:182]
    # Fit the slanted edge at half contrast, bin orthogonal distances at 4x.
    left=roi[:,:14].mean(1)
    right=roi[:,-14:].mean(1)
    if np.median(right-left)<65:
        raise ValueError('Insufficient edge contrast')
    norm=(roi-left[:,None])/np.maximum(1,(right-left)[:,None])
    y,x=np.indices(roi.shape)
    cross=(norm>.5).argmax(1)
    m,c=np.polyfit(y[:,0],cross,1)
    if not .05<m<.16 or np.std(cross-m*y[:,0])>1.5:
        raise ValueError('Misaligned or blurred edge')
    dist=(x-m*y-c)/np.sqrt(1+m*m)
    bins=np.linspace(-12,12,97)
    n=np.histogram(dist,bins)[0]
    if min(n)<5:
        raise ValueError('Missing edge samples')
    esf=np.histogram(dist,bins,weights=norm)[0]/n
    lsf=np.diff(esf)*np.hamming(95)
    spec=abs(np.fft.rfft(lsf,1024))
    if spec[0]<.5:
        raise ValueError('Unstable edge')
    curve=spec/spec[0]
    below=np.flatnonzero(curve[:129]<.5)
    freq=float(below[0]/256) if len(below) else .5
    chroma=b[:,:,2].astype(float)-b[:,:,0]
    contrast=[]
    for j in range(4):
        row=chroma[80+j*32:96+j*32,265:600].mean(0)
        contrast.append(float(np.std(row)))
    if contrast[0]<18:
        raise ValueError('Missing chroma pattern')
    text=[float(gray[209+j*27:229+j*27,260:425].std()) for j in range(3)]
    return dict(mtf50_cyc_per_sample=freq,mtf50_capped=not len(below),
                chroma_contrast=contrast,text_rms=text,mtf=curve[:129:8].tolist())


def summarize_spatial(samples):
    out={}
    for mode,rows in samples.items():
        if len(rows)>=5:
            out[mode]={k:np.median([r[k] for r in rows],axis=0).tolist() for k in rows[0]}
            out[mode]['samples']=len(rows)
    return out


class Pacing:
    """Compare visible IDs, keeping unobserved camera intervals out of the evidence."""
    def __init__(self):
        self.samples=[[],[]]

    def add(self,k,t,v):
        self.samples[k].append((t,v))

    @staticmethod
    def _timeline(samples):
        # A corrupt high ID with correct parity must not invalidate the entire
        # remaining clip. Retain the longest nondecreasing subsequence. Indices
        # preserve every hole in the sequence, including rejected codes.
        tails,ends,previous=[],[],{}
        for j,(_,v) in enumerate(samples):
            if v is None or not 1<=v<=110:
                continue
            n=bisect_right(tails,v)
            previous[j]=ends[n-1] if n else None
            if n==len(tails):
                tails.append(v)
                ends.append(j)
            else:
                tails[n]=v
                ends[n]=j
        keep=[]
        j=ends[-1] if ends else None
        while j is not None:
            keep.append(j)
            j=previous[j]
        visible=defaultdict(list)
        for j in reversed(keep):
            visible[samples[j][1]].append(j)
        return visible,len(samples)-len(keep)

    def report(self,step):
        (host,hu),(pad,pu)=map(self._timeline,self.samples)
        # A long outage is more damaging than a single absent camera frame.
        gaps=[b[0]-a[0] for a,b in zip(self.samples[0],self.samples[0][1:]) if b[0]-a[0]>step*1.6]
        lost=sum(round(g/step)-1 for g in gaps) if step>0 else 0
        result=dict(valid=False,unread_samples=[hu,pu],active_gaps=len(gaps),
                    estimated_gap_samples=lost,
                    camera_fps=round(1/step,1) if step>0 else None)
        if min(len(host),len(pad))<40:
            return dict(result,reason='Need both screens and more distinct frames')
        lo=max(min(host),min(pad))+1
        hi=min(max(host),max(pad))-1
        observed=[i for i in host if lo<=i<=hi]
        if len(observed)<40:
            return dict(result,reason='Short overlap')
        missing=[i for i in observed if i not in pad]
        common=[i for i in observed if i in pad]
        if not .003<=step<=1/114:
            result['reason']='Use an original 120 or 240 fps recording with capture timestamps.'
        elif lost>=.01*len(self.samples[0]):
            result['reason']='Too many camera or target tracking gaps.'
        elif len(common)<40 or max(hu,pu)>=.3*len(observed):
            result['reason']='Too few matched IDs or too many unreadable samples. Check focus and exposure.'
        valid='reason' not in result

        # A continuous run needs every camera sample, including both boundaries.
        # Absolute durations have two uncertain edges. Subtract the largest
        # possible host duration from the smallest possible GamePad duration
        # before calling a difference positive.
        def windows(samples,visible):
            ids=list(visible)
            runs={}
            for prev,i,nxt in zip(ids,ids[1:],ids[2:]):
                left,right=visible[prev][-1],visible[nxt][0]
                first,last=visible[i][0],visible[i][-1]
                clean=(right-left==len(visible[i])+1 and all(
                    0<samples[j][0]-samples[j-1][0]<=1.6*step for j in range(left+1,right+1)))
                low=samples[last][0]-samples[first][0]
                high=samples[right][0]-samples[left][0]
                runs[i]=(clean,low,high)
            return runs

        h,p=map(windows,self.samples,(host,pad))
        likely=[]
        pad_ids=list(pad)
        for i in missing:
            n=bisect_right(pad_ids,i)
            before,after=pad[pad_ids[n-1]],pad[pad_ids[n]]
            a,b=before[-1],after[0]
            if (valid and min(len(host[i]),len(before),len(after))>=2 and h[i][0] and b==a+1 and
                    0<self.samples[1][b][0]-self.samples[1][a][0]<=1.6*step):
                likely.append(i)
        holds,uncertain={},[]
        for i in common:
            extra=p[i][1]-h[i][1]
            if extra>=.012:
                if valid and p[i][0] and h[i][0] and p[i][1]-h[i][2]>1e-6:
                    holds[i]=round(extra*1000,2)
                else:
                    uncertain.append(i)
        # Never turn the time between two nonadjacent matched IDs into a stall.
        intervals=[]
        for i,j in zip(common,common[1:]):
            if valid and p[i][0] and pad[i][-1]+1==pad[j][0]:
                intervals.append(round((self.samples[1][pad[j][0]][0]-self.samples[1][pad[i][0]][0])*1000,2))
        return dict(result,valid=valid,host_ids=len(observed),matched=len(common),
                    host_unseen_ids=[i for i in range(lo,hi+1) if i not in host],
                    missing_ids=missing,likely_skipped_ids=likely,
                    uncertain_ids=[i for i in missing if i not in likely],
                    longer_holds_ms=holds,uncertain_hold_ids=uncertain,interval_ms=intervals)


def lamp_card():
    a=np.full((320,640),255,np.uint8)
    a[60:260,60:260]=cv.aruco.generateImageMarker(DICT,45,200)
    cv.circle(a,(480,160),48,0,3)
    return a


def find_lamp(image):
    corners,ids,_=cv.aruco.ArucoDetector(DICT).detectMarkers(image)
    if ids is None or list(ids.ravel()).count(45)!=1:
        return None
    p=corners[list(ids.ravel()).index(45)][0]
    H=cv.getPerspectiveTransform(np.float32([[60,60],[260,60],[260,260],[60,260]]),p)
    x,y=cv.perspectiveTransform(np.float32([[[480,160]]]),H)[0,0]
    r=int(np.linalg.norm(p[1]-p[0])*.15)
    x,y=int(x),int(y)
    if r<4 or x<r or y<r or x+r>=image.shape[1] or y+r>=image.shape[0]:
        return None
    return (slice(y-r,y+r),slice(x-r,x+r))


class Lamp:
    def __init__(self):
        self.levels=[]
        self.roi=None

    def add(self,t,frame,scan):
        if scan:
            self.roi=find_lamp(frame)
        if self.roi:
            self.levels.append((t,float(np.percentile(frame[self.roi].max(2),95))))

    def report(self,remote,step):
        if len(self.levels)<100:
            return None
        values=[v for t,v in self.levels]
        low,high=np.percentile(values,[10,98])
        if high-low<65:
            return None
        rises=[]
        last=-1
        armed=False
        for t,v in self.levels:
            if t-last>step*1.7:
                armed=False
            if v<low+.25*(high-low):
                armed=True
            if armed and v>low+.70*(high-low):
                rises.append(t)
                armed=False
            last=t
        if len(rises)!=12:
            return None
        delays={}
        for i,t in enumerate(rises,1):
            if 64+i in remote and 0<=remote[64+i][0]-t<.5:
                delays[i]=round((remote[64+i][0]-t)*1000,2)
        return delays if len(delays)>=8 else None
