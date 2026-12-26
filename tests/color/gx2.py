#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the actual bundled Latte ALU instructions on a host.

This tiny interpreter accepts only the modes in display.psh. It starts at the
UNORM texture sample and stops before quantization to the display target.
It can't test GX2 bindings, the hardware decoder, HDMI or the GamePad panel.
"""
from pathlib import Path
import os
import re
import shlex
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'src/wiiu'


def pixel_program(name='display'):
    header = (SRC / ('shaders/'+name+'.h')).read_text()
    blob = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', header))
    assert blob[:4] == b'Gfx2'
    off = 32
    while off < len(blob):
        marker, size, _, _, kind, count, _, _ = struct.unpack_from('>4s7I', blob, off)
        assert marker == b'BLK{' and size == 32
        if kind == 7:
            return blob[off + size:off + size + count]
        off += size + count
    raise AssertionError('missing pixel program')


def program_steps():
    code = pixel_program()
    tex, tcf, start, acf, export, swizzle = struct.unpack_from('<6I', code)
    assert export == 0 and swizzle & 0xfff == 0xa88  # R0.xyz1
    assert (tcf >> 10) & 7 == 1
    for i, channels in enumerate(((0, 7, 7, 7), (7, 0, 1, 7))):
        a, b, c = struct.unpack_from('<III', code, tex * 8 + i * 16)
        assert (a & 31, a >> 8 & 255, b & 127, c >> 15 & 31) == (16, i, 1, i)
        assert tuple((b >> (9 + 3*j)) & 7 for j in range(4)) == channels
    groups, batch = [], []
    for i in range((acf >> 18 & 127) + 1):
        a, b = struct.unpack_from('<II', code, ((start & 0x3fffff) + i) * 8)
        op3 = b >> 13 & 31 if b >> 15 & 7 else 0
        assert op3 == 16 or (not op3 and b & 16 and (b >> 7 & 2047) in (0, 1))
        assert not (b >> 31)  # no intermediate saturation
        dst = (b >> 21 & 127, b >> 29 & 3)
        args = [a & 8191, a >> 13 & 8191] + ([b & 8191] if op3 else [])
        batch.append((dst, 2 if op3 else (b >> 7 & 1), args))
        if a >> 31:
            groups.append(batch)
            batch = []
    assert not batch
    return groups


def check_schedule(groups):
    # Keep display.psh's conservative schedule. A group can broadcast one
    # GPR per source slot/channel and uses just one xy or zw uniform pair.
    for group in groups:
        reads, pairs = {}, set()
        for _, _, args in group:
            for slot, operand in enumerate(args):
                reg, chan = operand & 511, (operand >> 10) & 3
                if reg < 128:
                    assert reads.setdefault((slot, chan), reg) == reg, group
                else:
                    assert reg in (256, 257), group
                    pairs.add((reg, chan // 2))
        assert len(pairs) <= 1, group


def shade(groups, coeff, y, u, v):
    regs = {0: [None]*4, 1: [y/255, u/255, v/255, None],
            256: coeff[:4], 257: coeff[4:]}
    for group in groups:
        # Parallel lanes must all read the previous group's register values.
        updates = {}
        for dest, op, args in group:
            inputs = [regs[x & 511][(x >> 10) & 3] * (-1 if x & 4096 else 1) for x in args]
            a, b = inputs[:2]
            assert dest not in updates
            updates[dest] = a+b if op == 0 else a*b if op == 1 else a*b+inputs[2]
        for (reg, chan), value in updates.items():
            regs[reg][chan] = value
    return [x * 255 for x in regs[0][:3]]


def uniforms():
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'coefficients'
        cmd = shlex.split(os.environ.get('CC', 'cc'))
        cmd += ['-std=c11', '-I'+str(SRC), '-I'+str(ROOT/'third_party/moonlight-common-c/src'),
                str(SRC/'video_color.c'), '-x', 'c', '-', '-o', str(exe)]
        subprocess.run(cmd, check=True, input=b"""
#include "video_color.h"
#include <stdio.h>
int main(void) {
    for (int l=1; l<=3; ++l) for (int m=1; m<=2; ++m) {
        float c[8];
        video_color_uniforms((video_color_t){.levels=l,.matrix=m}, c);
        if (fwrite(c, sizeof c, 1, stdout) != 1) return 1;
    }
}
""")
        return list(struct.iter_unpack('=8f', subprocess.check_output([exe])))


def check():
    groups = program_steps()
    check_schedule(groups)
    cases = 0
    for idx, coeff in enumerate(uniforms()):
        limited, legacy = idx < 2, idx >= 4
        # Independent rounded reference coefficients for nonlinear SDR.
        r, gu, gv, b = ((1.5748, .187324, .468124, 1.8556) if idx % 2
                        else (1.402, .344136, .714136, 1.772))
        if legacy:
            r, gu, gv, b = 1.13983, .39465, .58060, 2.03211
        neutral = 127.5 if legacy else 128
        for y in range(256):
            for u, v in [(128,128), (16,240), (240,16), (90,240), (54,34),
                         (240,110), (0,255), (255,0), (16,16), (240,240)]:
                yy = (y-16)*255/219 if limited else y
                cb = (u-neutral)*(255/224 if limited else 1)
                cr = (v-neutral)*(255/224 if limited else 1)
                expected = (yy+r*cr, yy-gu*cb-gv*cr, yy+b*cb)
                got = shade(groups, coeff, y, u, v)
                assert max(abs(a-b) for a,b in zip(got, expected)) < .001, (idx, y, u, v, got, expected)
                cases += 1
    print(f'PASS bundled GX2 shader arithmetic: {cases} vectors')


if __name__ == '__main__':
    check()
