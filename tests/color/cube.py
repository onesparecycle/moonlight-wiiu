"""Run from the WarpU RC3.9.2 source root. Requires Python, NumPy, FFmpeg/libx264 and cc."""
from itertools import product
import sys
import numpy as np
sys.path.insert(0,'tests/color')
from h264 import run
from gx2 import program_steps,shade,uniforms
rgb=np.array(list(product(np.rint(np.linspace(0,255,17)).astype(int),repeat=3)))
w,h=854,480
a=np.zeros((14,h,w,3),dtype='uint8')
for i,c in enumerate(rgb):
    j=i%375
    x,y=26+j%25*32,j//25*32
    a[i//375,y:y+32,x:x+32]=c
g,u=program_steps(),uniforms()
print("4913 colors; columns: range, matrix, renderer, MAE/channel, p95 & max worst channel, black, white")
for k,(levels,matrix) in enumerate(product(['tv','pc'],['smpte170m','bt709'])):
    enc=run('ffmpeg',['-f','rawvideo','-pix_fmt','rgb24','-s','854x480','-r','60','-i','pipe:0','-vf',f'scale=out_range={levels}:out_color_matrix={matrix},format=yuv420p','-c:v','libx264','-threads','1','-qp','12','-tune','zerolatency','-colorspace',matrix,'-color_range',levels,'-f','h264','pipe:1'],a.tobytes())
    d=run('ffmpeg',['-f','h264','-i','pipe:0','-vf',f'scale=in_range={levels}:out_range={levels},format=nv12','-f','rawvideo','pipe:1'],enc)
    assert len(d)==14*w*h*3//2
    samples=[]
    for i in range(len(rgb)):
        j=i%375
        x,y=42+j%25*32,16+j//25*32
        o=i//375*w*h*3//2
        uv=o+w*h+y//2*w+x
        samples.append((d[o+y*w+x],d[uv],d[uv+1]))
    for idx,name in [(4,'legacy'),(k,'correct'),(k^1,'wrong-matrix'),(k^2,'wrong-range')]:
        v=np.array([shade(g,u[idx],*p) for p in samples])
        if idx==4:
            # Independently evaluate the original port's literal coefficients.
            Y,U,V=np.array(samples).T.astype(float)
            U-=127.5
            V-=127.5
            old=np.column_stack([Y+1.13983*V,Y-0.39465*U-0.58060*V,Y+2.03211*U])
            assert abs(v-old).max()<0.0001
        v=np.rint(v).clip(0,255).astype(int)
        e=abs(v-rgb)
        print(levels,matrix,name,round(e.mean(),3),*np.percentile(e.max(axis=1),[95,100]),v[0],v[-1])
