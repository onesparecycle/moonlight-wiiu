"""Synthetic motion round trip. Run from the source root, like measure_sdr.py."""
import sys
import numpy as np
sys.path.insert(0,'tests/color')
from h264 import run
from gx2 import program_steps,shade,uniforms
w,h,n=854,480,180
src=run('ffmpeg',['-f','lavfi','-i','testsrc2=size=854x480:rate=60,format=rgb24','-frames:v',str(n),'-pix_fmt','rgb24','-f','rawvideo','-'],b'')
rgb=np.frombuffer(src,np.uint8).reshape(n,h,w,3)
enc=run('ffmpeg',['-f','rawvideo','-pix_fmt','rgb24','-s','854x480','-r','60','-i','pipe:0','-vf','scale=out_range=tv:out_color_matrix=bt709,format=yuv420p','-c:v','libx264','-threads','3','-preset','veryfast','-b:v','3500k','-maxrate','3500k','-bufsize','350k','-tune','zerolatency','-x264-params','nal-hrd=cbr','-g','60','-colorspace','bt709','-color_range','tv','-f','h264','pipe:1'],src)
d=run('ffmpeg',['-f','h264','-i','pipe:0','-vf','scale=in_range=tv:out_range=tv,format=nv12','-f','rawvideo','pipe:1'],enc)
assert len(d)==n*w*h*3//2
g,u=program_steps(),uniforms()
rng=np.random.default_rng(392)
t=np.repeat(np.arange(n),256)
x=rng.integers(w,size=len(t))
y=rng.integers(h,size=len(t))
ref=rgb[t,y,x].astype(int)
offset=t*(w*h*3//2)
uv=offset+w*h+(y//2)*w+x//2*2
raw=np.frombuffer(d,np.uint8)
samples=list(zip(raw[offset+y*w+x].tolist(),raw[uv].tolist(),raw[uv+1].tolist()))
print('BT.709 limited, 854x480, 60 FPS, 180 frames, kbps',round(len(enc)*8/3000,1),'samples',len(t))
for idx,name in [(4,'legacy'),(1,'correct'),(0,'wrong-matrix')]:
    v=np.rint([shade(g,u[idx],*p) for p in samples]).clip(0,255).astype(int)
    e=abs(v-ref)
    print(name,'MAE/channel',round(e.mean(),3),'p95, p99 and max of worst channel',np.percentile(e.max(axis=1),[95,99,100]))

# Compare point with centered bilinear reconstruction using the same decoded
# pixels and the same shader. Clamp UV indices at each edge, as on GX2.
uv_plane=raw.reshape(n,-1)[:,w*h:].reshape(n,h//2,w//2,2)
cx,cy=(x-.5)/2,(y-.5)/2
ix,iy=np.floor(cx).astype(int),np.floor(cy).astype(int)
fx,fy=(cx-ix)[:,None],(cy-iy)[:,None]
def at(dx,dy):
    return uv_plane[t,(iy+dy).clip(0,h//2-1),(ix+dx).clip(0,w//2-1)]
smooth=(at(0,0)*(1-fx)+at(1,0)*fx)*(1-fy)+(at(0,1)*(1-fx)+at(1,1)*fx)*fy
for label,uvs in [('point',np.array(samples)[:,1:]),('bilinear',smooth)]:
    out=np.rint([shade(g,u[1],p[0],*chroma) for p,chroma in zip(samples,uvs)]).clip(0,255)
    errors=abs(out-ref)
    print(label,'MAE/channel',round(errors.mean(),3),'p95, p99, max',np.percentile(errors.max(axis=1),[95,99,100]))

# Offline feasibility study only. Use four nearby 2x2 luma means to
# downweight chroma across luminance boundaries. No console cost assumed.
def luma(dx,dy):
    xx=(ix+dx).clip(0,w//2-1)*2
    yy=(iy+dy).clip(0,h//2-1)*2
    addr=offset+yy*w+xx
    return sum(raw[addr+delta].astype(float) for delta in (0,1,w,w+1))*.25
Y=raw[offset+y*w+x].astype(float)
for phase in (0,.25):
    # For even luma x the centered fraction is .75, otherwise .25.
    wx=fx+phase
    for sigma in (None,16,32):
        num=np.zeros_like(smooth)
        den=np.zeros_like(fx)
        for dx,dy in [(0,0),(1,0),(0,1),(1,1)]:
            weight=(wx if dx else 1-wx)*(fy if dy else 1-fy)
            if sigma:
                weight=weight/(1+((Y-luma(dx,dy))[:,None]/sigma)**2)
            num+=at(dx,dy)*weight
            den+=weight
        uv=num/den
        if not phase and not sigma: assert np.allclose(uv,smooth)
        out=np.rint([shade(g,u[1],p[0],*pair) for p,pair in zip(samples,uv)]).clip(0,255)
        errors=abs(out-ref)
        print('phase',phase,'sigma',sigma,'MAE/channel',round(errors.mean(),3),'p95, p99, max',np.percentile(errors.max(axis=1),[95,99,100]))
# Cheaper four-fetch candidate. Interpolate only if the pixel differs from
# its own 2x2 luma mean. Uniform blocks keep their original UV pair.
base=np.array(samples)[:,1:].astype(float)
avg=luma(x%2==0,y%2==0)
alpha=np.clip(((Y-avg)/32)**2,0,1)
gated=base+(smooth-base)*alpha[:,None]
out=np.rint([shade(g,u[1],p[0],*pair) for p,pair in zip(samples,gated)]).clip(0,255)
errors=abs(out-ref)
print('gated MAE/channel',round(errors.mean(),3),'p95, p99, max',np.percentile(errors.max(axis=1),[95,99,100]))
