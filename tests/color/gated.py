# SPDX-License-Identifier: GPL-3.0-or-later
"""Decode the packaged GX2 instructions. Supply four ideal texture reads."""
from math import floor
from random import Random
from struct import unpack_from
from gx2 import pixel_program, uniforms, shade, program_steps

code=pixel_program('gated')
a,ac,t,tc,b,bc,export,mask=unpack_from('<8I',code)
assert not export and mask&4095==0xa88 and (tc>>10)&7==3
reads=[]
for i in range(4):
    x,y,z=unpack_from('<III',code,t*8+i*16)
    assert x&31==16
    reads.append((x>>8&255,x>>16&127,y&127,z>>15&31,tuple((y>>(9+3*j))&7 for j in range(4))))
assert reads==[(0,0,1,0,(0,7,7,7)),(1,0,1,0,(7,0,1,7)),(1,0,2,1,(7,0,1,7)),(0,3,2,1,(0,7,7,7))]

def clause(start,control):
    groups=[]
    pending=[]
    for i in range((control>>18&127)+1):
        x,y=unpack_from('<II',code,(start+i)*8)
        op3=y>>13&31 if y>>15&7 else 0
        op=999 if op3==16 else y>>7&2047
        assert op in (0,1,4,20,999) and not y>>31
        args=[x&8191,x>>13&8191,y&8191][:1 if op==20 else 3 if op3 else 2]
        pending.append((y>>21&127,y>>29&3,op,args))
        if x>>31:
            groups.append(pending)
            pending=[]
    assert not pending
    return groups

def run(groups,r):
    for group in groups:
        changes={}
        for reg,ch,op,args in group:
            v=[r[o&511][o>>10&3]*(-1 if o&4096 else 1) for o in args]
            assert (reg,ch) not in changes
            changes[reg,ch]=(v[0]+v[1] if op==0 else v[0]*v[1] if op==1 else
                             min(v) if op==4 else floor(v[0]) if op==20 else v[0]*v[1]+v[2])
        for (reg,ch),value in changes.items():r[reg][ch]=value

first,last=clause(a,ac),clause(b,bc)
rng=Random(393)
base=program_steps()
for coeff in uniforms()[:4]:
    for i in range(2048):
        x,y=rng.randrange(854),rng.randrange(480)
        Y,U,V,avg,u,v=[rng.randrange(256) for _ in range(6)]
        r={0:[(x+.5)/854,(y+.5)/480,0,0],3:[0]*4,256:coeff[:4],257:coeff[4:],
           258:[427,240,1/427,1/240],259:[255/32,1,.5,.5]}
        run(first,r)
        assert abs(r[3][0]-(x//2+.5)/427)<1e-6 and abs(r[3][1]-(y//2+.5)/240)<1e-6
        r[1]=[Y/255,U/255,V/255,0]
        r[2]=[avg/255,u/255,v/255,0]
        run(last,r)
        f=min(1,((Y-avg)/32)**2)
        ref=shade(base,coeff,Y,U+(u-U)*f,V+(v-V)*f)
        assert max(abs(255*q-w) for q,w in zip(r[0],ref))<1e-5
print('PASS 8192 adaptive GX2 instruction vectors and sampler bindings')
