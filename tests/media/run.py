#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a native host harness from the client source and run it without a Wii U SDK."""

import os
import shlex
import subprocess
import tempfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CLIENT = ROOT / "src/wiiu"
COMMON = ROOT / "third_party/moonlight-common-c/src"

# Keep a single source of truth for the production functions. Fail loudly on
# refactors that invalidate the boundaries rather than testing an outdated copy.
REGIONS = [
    ("wiiu.h", "// Only change", "void wiiu_stream_init"),
    ("wiiu.h", "#define NUM_BUFFERS", "extern AUDIO"),
    ("wiiu.c", "wiiu_media_config_t media_config", "void wiiu_stream_init"),
    ("wiiu.c", "static yuv_texture_t* take_oldest", "static void draw_video"),
    ("wiiu.c", "void wiiu_stream_draw(void)", "void wiiu_stream_fini"),
    ("decode.c", "#define DECODER_BUFFER_SIZE", "static bool createYUVTextures"),
    ("decode.c", "static int wiiu_decoder_submit_decode_unit", "DECODER_RENDERER_CALLBACKS decoder_callbacks_wiiu"),
    ("decode.c", "int bench_submit(", None),
    ("input.c", "static atomic_uint rumbleCommand", "static short probe_slots"),
    ("audio.c", "static short* pcmBuffer", "static void sdl_renderer_cleanup(void);"),
    ("audio.c", "static void sdl_renderer_decode_and_play_sample", "AUDIO_RENDERER_CALLBACKS audio_callbacks_wiiu"),
]


def run():
    with tempfile.TemporaryDirectory(prefix="moonlight-media-") as tmp:
        path = Path(tmp)
        with (path / "client.inc").open("w") as out:
            for name, first, last in REGIONS:
                source = (CLIENT / name).read_text()
                start = source.index(first)
                end = source.index(last, start) if last else len(source)
                line = source.count("\n", 0, start) + 1
                print(f'#line {line} "src/wiiu/{name}"', file=out)
                print(source[start:end], file=out)
        cmd = shlex.split(os.environ.get("CC", "cc"))
        cmd += shlex.split(os.environ.get("CFLAGS", "-O2"))
        cmd += ["-std=c11", "-I", str(COMMON), "-I", str(CLIENT), "-I", tmp,
                str(HERE / "test.c"), str(CLIENT / "video_color.c"),
                "-o", str(path / "test")]
        subprocess.run(cmd, check=True)
        subprocess.run([str(path / "test")], check=True)


if __name__ == "__main__":
    run()
