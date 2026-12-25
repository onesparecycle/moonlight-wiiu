#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Optional encoded round trip. Requires FFmpeg with libx264 and ffprobe."""
import json
import subprocess
from gx2 import program_steps, shade, uniforms

WIDTH, HEIGHT = 854, 480
# Seven 122-pixel columns keep both NV12 components aligned at boundaries.
gray = [0,4,8,12,16,20,24,32,48,64,128,191,207,223,227,231,235,239,243,251,255]
swatches = [(v,v,v) for v in gray] + [
    (191,191,0), (0,191,191), (0,191,0), (191,0,191), (191,0,0), (0,0,191), (191,191,191)]
source = b''.join(b''.join(bytes(c)*122 for c in swatches[row:row+7])*120 for row in range(0,28,7))
assert len(source) == WIDTH * HEIGHT * 3

def run(tool, args, data):
    return subprocess.run([tool, '-v', 'error'] + args, input=data, stdout=subprocess.PIPE,
                          check=True).stdout


def test():
    groups, tables = program_steps(), uniforms()
    for i, (levels, matrix) in enumerate([('tv','smpte170m'),('tv','bt709'),
                                          ('pc','smpte170m'),('pc','bt709')]):
        encoded = run('ffmpeg', ['-f','rawvideo','-pix_fmt','rgb24','-s','854x480','-r','60',
            '-i','pipe:0','-vf',f'scale=out_range={levels}:out_color_matrix={matrix},format=yuv420p',
            '-c:v','libx264','-threads','1','-profile:v','high','-qp','12','-tune','zerolatency',
            '-colorspace',matrix,'-color_range',levels,'-f','h264','pipe:1'],source)
        info = json.loads(run('ffprobe',['-f','h264','-show_streams','-of','json','pipe:0'],encoded))['streams'][0]
        assert info['color_range'] == levels and info['color_space'] == matrix, info
        # Force equal input/output ranges when packing the decoded planes.
        data = run('ffmpeg',['-f','h264','-i','pipe:0','-vf',
             f'scale=in_range={levels}:out_range={levels},format=nv12','-f','rawvideo','pipe:1'],encoded)
        assert len(data) == WIDTH*HEIGHT*3//2
        peaks = [0,0]
        for j, rgb in enumerate(swatches):
            x, y = 122*(j%7)+60, 120*(j//7)+60
            uv = WIDTH * HEIGHT + WIDTH*(y//2)+x
            yuv = data[WIDTH*y+x], data[uv], data[uv+1]
            for k, table in enumerate((tables[i], tables[4])):
                actual = [min(255,max(0,round(c))) for c in shade(groups,table,*yuv)]
                peaks[k] = max(peaks[k],max(abs(a-b) for a,b in zip(actual,rgb)))
                if k == 0:
                    assert max(abs(a-b) for a,b in zip(actual,rgb)) <= 3, (info['color_range'],matrix,rgb,yuv,actual)
        print(f'{levels:2}  {matrix:9}  {len(swatches)} patches  max RGB error {peaks[0]}  legacy {peaks[1]}')


if __name__ == '__main__':
    test()
