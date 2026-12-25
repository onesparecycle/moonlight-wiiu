#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the NV12 shader's arithmetic with production uniforms on a host C compiler."""

import os
import re
import shlex
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CLIENT = ROOT / "src/wiiu"
COMMON = ROOT / "third_party/moonlight-common-c/src"


def shader_alu():
    shader = (CLIENT / "shaders/display.psh").read_text()
    assert "SAMPLE R1.x___, R0.xy0x, t0, s0" in shader
    assert "SAMPLE R1._xy_, R0.xy0x, t1, s1" in shader
    assert "EXP_DONE: PIX0, R0.xyz1" in shader
    clause = shader.split("01 ALU:")[1].split("02 EXP_DONE:")[0].strip().splitlines()
    assert clause[0].endswith(f"CNT({len(clause) - 1})")
    operations = {"ADD": "{} + {}", "MUL": "{} * {}", "MULADD": "{} * {} + {}"}
    # All slots in an ALU group read the old register values in parallel.
    writes = []
    for i, line in enumerate(clause[1:]):
        group, op, args = re.fullmatch(r"\s*(\d*)\s*[xyzw]:\s+(\w+)\s+(.+)", line).groups()
        if group:
            yield from writes
            writes = []
        dest, *inputs = args.split(", ")
        yield f"float tmp{i} = {operations[op].format(*inputs)};"
        writes.append(f"{dest} = tmp{i};")
    yield from writes


with tempfile.TemporaryDirectory(prefix="warpu-color-") as tmp:
    path = Path(tmp)
    (path / "alu.inc").write_text("\n".join(shader_alu()))
    cmd = shlex.split(os.environ.get("CC", "cc")) + shlex.split(os.environ.get("CFLAGS", "-O2"))
    cmd += ["-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(COMMON), "-I", str(CLIENT),
            "-I", tmp, str(HERE / "test.c"), str(CLIENT / "video_color.c"), "-lm", "-o", str(path / "test")]
    subprocess.run(cmd, check=True)
    subprocess.run([str(path / "test")], check=True)
