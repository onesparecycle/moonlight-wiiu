"""Reproducible H.264 stress set. Run from repository root with Pillow, NumPy and FFmpeg."""
from PIL import Image
import numpy as np
from h264 import run
from gx2 import uniforms
W,H=854,480
y,x=np.indices((H,W))
fx,fy=(x%2*.5+.25),(y%2*.5+.25)
ix,iy=(x-1)//2,(y-1)//2
c=uniforms()[1]
def compare(name,ref):
    enc=run('ffmpeg',['-f','rawvideo','-pix_fmt','rgb24','-s','854x480','-i','pipe:0','-vf','scale=out_range=tv:out_color_matrix=bt709,format=yuv420p','-c:v','libx264','-threads','1','-qp','18','-colorspace','bt709','-color_range','tv','-f','h264','pipe:1'],ref.tobytes())
    raw=run('ffmpeg',['-f','h264','-i','pipe:0','-pix_fmt','nv12','-f','rawvideo','pipe:1'],enc)
    Y=np.frombuffer(raw[:W*H],np.uint8).reshape(H,W).astype(float)
    uv=np.frombuffer(raw[W*H:],np.uint8).reshape(H//2,W//2,2).astype(float)
    center=Y.reshape(H//2,2,W//2,2).mean((1,3))
    def score(p):
        u,v=(p-128).transpose(2,0,1)
        yy=(Y-16)*c[2]
        rgb=np.stack([yy+v*c[4],yy+u*c[6]+v*c[7],yy+u*c[5]],axis=-1)
        e=abs(rgb.round().clip(0,255)-ref)
        return '%.3f/%d'%(e.mean(),np.percentile(e.max(2),99))
    scores=[score(uv[y//2,x//2])]
    for sigma in [None,16]:
        num=np.zeros((H,W,2))
        den=np.zeros_like(Y)
        for dx,dy in [(0,0),(1,0),(0,1),(1,1)]:
            j,i=(iy+dy).clip(0,H//2-1),(ix+dx).clip(0,W//2-1)
            w=(fx if dx else 1-fx)*(fy if dy else 1-fy)
            if sigma:w=w/(1+((Y-center[j,i])/sigma)**2)
            num+=uv[j,i]*w[...,None]
            den+=w
        interp=num/den[...,None]
        scores.append(score(interp))
        if not sigma:
            base=uv[y//2,x//2]
            alpha=((Y-center[y//2,x//2])/32)**2
            scores.append(score(base+(interp-base)*alpha.clip(0,1)[...,None]))
    print(name,*scores)
print('MAE / p99 worst channel: point, bilinear, gated, luma guide 16')
for name in ['computers','color-ru','about','ip-wheels','calibration','live-ru']:
    compare(name,np.asarray(Image.open('docs/'+name+'.png').convert('RGB').resize((W,H),Image.Resampling.LANCZOS)))
for width in [1,2,3,7,16]:
    compare('stripes-'+str(width),np.where(((x//width)%2)[...,None],[255,48,48],[0,87,255]).astype('uint8'))
compare('gradients',np.stack([x*255//W,y*255//H,255-x*255//W],axis=-1).astype('uint8'))
