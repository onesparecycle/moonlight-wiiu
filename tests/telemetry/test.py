"""Run with python3 tests/telemetry/test.py on a POSIX host with a C11 compiler."""
import csv
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[2]


def records(f):
    with f.open(newline="") as stream:
        data = list(csv.DictReader(stream))
    assert not any(None in r or None in r.values() for r in data)
    return data


with tempfile.TemporaryDirectory() as folder:
    tmp = Path(folder)
    for header in ("coreinit/fastmutex.h", "coreinit/thread.h", "coreinit/time.h",
                   "gx2/mem.h", "gx2/texture.h", "gx2/utils.h", "gx2r/surface.h"):
        (tmp / header).parent.mkdir(exist_ok=True)
        (tmp / header).touch()
    subprocess.run([os.environ.get("CC", "cc"), "-std=gnu11", "-O1", "-pthread",
                    *shlex.split(os.environ.get("CFLAGS", "")),
                    "-I", str(tmp), "-I", "src/wiiu", "-I", "third_party/moonlight-common-c/src",
                    '-DLOG_DIR="logs"', "-DDETAIL_LIMIT=8192", "tests/telemetry/test.c",
                    "-o", str(tmp / "test")], cwd=root, check=True)
    subprocess.run([str(tmp / "test")], cwd=tmp, check=True, timeout=30)
    first, stress, capped = sorted((tmp / "logs").glob("*-summary.csv"))
    assert sum(int(r["presented"]) for r in records(first)) == 65
    frames = records(sorted((tmp / "logs").glob("*-frames.csv"))[0])
    assert len(frames) == 130
    assert [r["frame"] for r in frames[::2]] == [r["frame"] for r in frames[1::2]]
    events = [records(p) for p in sorted((tmp / "logs").glob("*-events.csv"))]
    assert any(r["event"] == "disconnect" and r["value"] == "-1" for r in events[0])
    saved = [r["value"] for r in events[1] if r["event"] == "stress"]
    assert len(saved) == len(set(saved))
    assert len(saved) + sum(int(r["telemetry_lost"]) for r in records(stress)) == 240000
    assert any(r["event"] == "detail_limit" for r in events[2])
    assert sum(int(r["presented"]) for r in records(capped)) == 400
    output = subprocess.check_output([sys.executable, root / "tools/inspect_logs.py", tmp / "logs"], text=True)
    assert "Decoded to present" in output and "size cap" in output
    print("Telemetry smoke test passed")
