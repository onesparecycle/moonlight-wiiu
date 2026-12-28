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
    first, stress, capped, trial, short = sorted((tmp / "logs").glob("*-summary.csv"))
    assert sum(int(r["presented"]) for r in records(first)) == 65
    frames = records(sorted((tmp / "logs").glob("*-frames.csv"))[0])
    assert len(frames) == 130
    assert frames[7]["held_us"]=="104" and frames[7]["stale_drops"]=="1"
    assert all(not r["held_us"] and not r["stale_drops"] for r in frames[::2])
    assert [r["frame"] for r in frames[::2]] == [r["frame"] for r in frames[1::2]]
    events = [records(p) for p in sorted((tmp / "logs").glob("*-events.csv"))]
    assert any(r["event"] == "disconnect" and r["value"] == "-1" for r in events[0])
    measured = {r["event"]: int(r["value"]) for r in events[3]}
    assert measured["av_video_first_us"]==4000 and measured["av_video_last_us"]==8000
    assert measured["av_audio_first_us"]==5000 and measured["av_audio_last_us"]==27000
    assert measured["av_stale"]==1
    assert measured["slow_run_60"]==measured["missed_peak_60"]==0 and measured["sd_mode"]==1
    assert measured["trial_version"] == measured["trial_done"] == measured["meter_reset"] == 1
    assert measured["trial_frames"] == 3540 and measured["trial_worst_us"] == 1016667
    assert measured["trial_lost"] == 0 and measured["trial_duration_us"] == 60_000_000
    assert measured["trial_trims"] == 1 and measured["trial_drops"] == 3
    assert int(events[3][-1]["elapsed_us"]) == 95_000_000
    assert events[3][-1]["event"] == "stop"
    partial = {r["event"]: int(r["value"]) for r in events[4]}
    assert "av_video_first_us" not in partial and "av_audio_last_us" not in partial
    assert partial["trial_duration_us"] == 59_500_000 and partial["trial_frames"] == 2
    assert partial["trial_drops"] == 2 and partial["trial_trims"] == 1 and not partial["trial_errors"]
    assert partial["dsu_reports"] == 42 and "meter_reset" not in partial
    assert events[4][-1] == {"elapsed_us": "76000000", "event": "stop", "value": "0"}
    assert sum(int(r["dropped"]) for r in records(short)) == 14
    assert sum(int(r["window_us"]) for r in records(short)) == 76_000_000
    saved = [r["value"] for r in events[1] if r["event"] == "stress"]
    assert len(saved) == len(set(saved))
    assert len(saved) + sum(int(r["telemetry_lost"]) for r in records(stress)) == 240000
    assert any(r["event"] == "detail_limit" for r in events[2])
    assert sum(int(r["presented"]) for r in records(capped)) == 400
    output = subprocess.check_output([sys.executable, root / "tools/inspect_logs.py", tmp / "logs"], text=True)
    assert "Decoded to present" in output and "size cap" in output
    # A busy / fully stalled / busy three-second stream must not report the
    # active-only 60 FPS as its effective rate.
    synthetic = tmp / "synthetic-summary.csv"
    fields = ["elapsed_us", "window_us", "submitted", "decoded", "presented", "video_bytes", "peak_frame_bytes", "idr",
              "assembly_avg_ms", "queue_avg_ms", "pending_peak", "decode_avg_us", "decode_p95_us", "gx2_wait_avg_us",
              "gx2_wait_p95_us", "draw_avg_us", "draw_p95_us", "dropped", "oversized", "decoder_errors", "audio_peak_ms",
              "audio_trims", "input_polls", "input_fresh", "telemetry_lost"]
    with synthetic.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        for elapsed, count in ((1_000_000, 60), (2_000_000, 0), (3_000_000, 60)):
            record = {key: 0 for key in fields}
            record.update({"elapsed_us": elapsed, "window_us": 1_000_000, "submitted": count,
                           "decoded": count, "presented": count})
            writer.writerow(record)
    synthetic_output = subprocess.check_output([sys.executable, root / "tools/inspect_logs.py", synthetic,
                                                "--html", tmp / "report.html", "--seconds", "60"], text=True)
    assert "Effective FPS 40.00" in synthetic_output
    assert "Active-window FPS 60.00" in synthetic_output
    assert (tmp / "report.html").read_text().count("<svg") == 1
    (tmp / "synthetic-events.csv").write_text(
        "elapsed_us,event,value\n500000,pad_release_ms,101\n"
        "2000000,sd_flush_us,4100\n2100000,audio_queue_empty,1\n2200000,audio_queue_empty,1\n")
    tail = subprocess.check_output([sys.executable, root / "tools/inspect_logs.py", synthetic, "--seconds", "2"], text=True)
    assert "Session 2.00 s" in tail and "audio_queue_empty=2" in tail and "pad_release_ms=" not in tail
    assert "SD flush" in tail and "4.10" in tail
    for extra, expected in [
        ("", "No DSU subscription recorded"),
        ("20000,dsu_unavailable,1\n", "DSU unavailable"),
        ("10000,dsu_subscribed,1\n2000000,dsu_expired,1\n2100000,dsu_subscribed,1\n"
         "3000000,dsu_reports,120\n3000000,dsu_io_errors,0\n",
         "2 subscriptions, 1 expiry, 120 reports sent")
    ]:
        (tmp/"synthetic-events.csv").write_text(
            "elapsed_us,event,value\n0,switch_mode,1\n1,dsu,1\n"+extra)
        out = subprocess.check_output([sys.executable, root/"tools/inspect_logs.py", synthetic,
                                       "--seconds","1","--html",tmp/"report.html"],text=True)
        for text in (out,(tmp/"report.html").read_text()):
            assert "Switch / DSU" in text and expected in text
    print("Telemetry smoke test passed")
