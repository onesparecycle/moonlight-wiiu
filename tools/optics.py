# SPDX-License-Identifier: GPL-3.0-or-later
"""Relative optical measurements in rectified 640 x 360 coordinates."""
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
    def __init__(self):
        self.times=[defaultdict(list),defaultdict(list)]
        self.unread=[0,0]
        self.last=[0,0]

    def add(self,k,t,v):
        if v is None or v<1 or v>110 or v<self.last[k]:
            self.unread[k]+=1
            return
        self.last[k]=v
        self.times[k][v].append(t)

    def report(self,step):
        host,pad=self.times
        if min(len(host),len(pad))<40:
            return dict(valid=False,reason='Need both screens and more distinct frames')
        lo=max(min(host),min(pad))+1
        hi=min(max(host),max(pad))-1
        observed=[i for i in host if lo<=i<=hi]
        if len(observed)<40:
            return dict(valid=False,reason='Short overlap')
        missing=[i for i in observed if i not in pad]
        common=[i for i in observed if i in pad]
        holds={}
        for i in common:
            # Only compare unbroken runs. Never bridge unreadable samples.
            if any(len(d[i])>1 and max(np.diff(d[i]))>step*1.6 for d in self.times):
                continue
            extra=(pad[i][-1]-pad[i][0])-(host[i][-1]-host[i][0])
            if extra>=.012:
                holds[i]=round(extra*1000,2)
        return dict(valid=len(common)>=40 and max(self.unread)<.3*len(observed),
                    host_ids=len(observed),matched=len(common),missing_ids=missing,
                    longer_holds_ms=holds,unread_samples=self.unread,
                    interval_ms=[round((pad[j][0]-pad[i][0])*1000,2) for i,j in zip(common,common[1:])])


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
