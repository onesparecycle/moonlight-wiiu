# SPDX-License-Identifier: GPL-3.0-or-later
"""End-to-end tests for the terminal and local HTML reports. No Wii U required."""
from pathlib import Path
import subprocess
import sys
import tempfile

tool = Path(__file__).resolve().parents[2] / "tools/inspect_logs.py"
second = 1_000_000
origin = 20 * second
start = origin + 15 * second
end = start + 60 * second
prefix = ("elapsed_us,event,value\n0,fps,60\n0,dsu,1\n0,meter_origin,1\n"
          f"19000000,meter_reset,1\n{origin},meter_origin,1\n{end},dsu_motor_probes,4\n")
clean = dict(duration_us=60 * second, frames=3600, p50_us=16667, p95_us=16667,
             p99_us=16667, worst_us=16667, gap33=0, gap50=0, gap100=0,
             drops=0, errors=0, trims=0, lost=0)


def events(**overrides):
    data = dict(clean, **overrides)
    block = dict(version=1, **data, done=1)
    return (prefix + "".join(f"{end},trial_{k},{v}\n" for k, v in block.items() if v is not None)
            + f"{end},stop,0\n")


def check(log, *expected, absent=(), failure=False):
    (folder / "test-events.csv").write_text(log)
    html = folder / "test.html"
    run = subprocess.run([sys.executable, tool, summary, "--html", html, "--seconds", "1"],
                         capture_output=True, text=True)
    assert run.returncode == int(failure), (run.returncode, run.stdout, run.stderr)
    for output in (run.stdout, html.read_text()):
        for phrase in expected:
            assert phrase in output, (phrase, output)
        for phrase in absent:
            assert phrase not in output, (phrase, output)


def trace(count, lost=0, skip=0):
    # The frame at exactly the right boundary is outside the trial but still
    # belongs to the final one-second summary. Earlier origins must be ignored.
    early = min(count, 3540 - skip)
    summary.write_text(
        "elapsed_us,window_us,submitted,decoded,presented,peak_frame_bytes,audio_peak_ms,"
        "pending_peak,dropped,oversized,decoder_errors,audio_trims,telemetry_lost\n"
        f"{end-second},{end-second},0,0,{early+2},0,0,0,0,0,0,0,{lost}\n"
        f"{end},{second},0,0,{count-early+1},0,0,0,0,0,0,0,0\n")
    stamps = [0, origin] + [start + i * second // 60 for i in range(skip, skip+count)] + [end]
    frames.write_text("elapsed_us,kind,frame,gx2_wait_us,draw_us\n" +
                      "".join(f"{us},present,{i},0,0\n" for i, us in enumerate(stamps)))


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    summary = folder / "test-summary.csv"
    frames = folder / "test-frames.csv"
    trace(3600)
    check(events(), "Fixed 60 s trial", "Trial FPS 60.00", "p99 16.67 ms",
          "Worst gap 16.67 ms (edges included)", "Frame trace matches", "Motor probes 4")
    color = ("0,color_range,0\n0,effective_levels,1\n0,levels_source,0\n"
             "0,effective_matrix,1\n0,matrix_source,0\n")
    check(events(), absent=("Last decoded SDR conversion",))
    check(events().replace(prefix, prefix+color), "limited (host request)", "BT.601 (host request)",
          absent=("Levels differ",))
    check(events().replace(prefix, prefix+color+"1,effective_levels,2\n1,levels_source,1\n"
                          "1,effective_matrix,2\n1,matrix_source,2\n"),
          "full (H.264 VUI)", "BT.709 (manual)", "Levels differ from the limited range")
    av = ("0,steam,1\n0,audio_backend_ax,1\n0,audio_ax_initial_ms,40\n0,audio_limit_ms,60\n"
          "0,display_age_ms,20\n0,av_stale,1\n0,av_video_mean_us,6789\n0,av_video_first_us,4000\n"
          "0,av_video_last_us,8000\n0,av_audio_mean_us,15000\n0,av_audio_first_us,5000\n"
          "0,av_audio_last_us,27000\n0,audio_ax_underruns,2\n0,audio_ax_silent_frames,960\n0,audio_ax_resyncs,0\n")
    check(events().replace(prefix, prefix+"0,display_age_ms,-1\n0,delivery_budget_us,40000\n1,delivery_budget_us,20000\n"),
          "Auto age · last budget 20 ms", absent=("Age limit -1",))
    check(events().replace(prefix, prefix+av), "Video queue mean 6.79 ms", "Audio queue mean 15.00 ms",
          "change +22.00 ms", "change +4.00 ms", "Age limit 20 ms", "Age evictions 1",
          "Audio renderer AX", "underruns 2", "inserted silence 20.00 ms", "resyncs 0")
    check(events().replace(prefix, prefix+"0,av_video_mean_us,0\n0,av_stale,0\n0,audio_backend_ax,0\n0,audio_ax_fallback,3\n"),
          "Video queue mean 0.00 ms", "Age evictions 0", "Audio renderer SDL", "AX fallback 3",
          absent=("Audio queue mean", "change +"))
    check(events(), absent=("Video queue mean", "Audio renderer", "Age evictions"))
    trace(3540, skip=60)
    check(events(frames=3540, worst_us=second, gap33=1, gap50=1, gap100=1),
          "Trial FPS 59.00", "Worst gap 1000.00 ms", "Frame trace matches")
    trace(3540)
    stall = events(frames=3540, worst_us=1016667, gap33=1, gap50=1, gap100=1,
                   drops=3, trims=1)
    check(stall, "Trial FPS 59.00", "p99 16.67 ms", "Worst gap 1016.67 ms",
          "Frame trace matches", "Drops 3", "audio trims 1")
    check(stall.replace("trial_p50_us,16667", "trial_p50_us,16666"), "Frame trace disagrees",
          absent=("Frame trace matches",))
    frames.write_text(frames.read_text().splitlines(keepends=True)[0])
    check(stall, "Frame trace incomplete", absent=("Frame trace matches",))
    frames.unlink()
    check(stall, "Trial FPS 59.00", absent=("Frame trace matches",))
    check(events(duration_us=59 * second, frames=3540), "Short run", "Trial FPS 60.00")
    check(events(frames=0, p50_us=0, p95_us=0, p99_us=0,
                 worst_us=60 * second, gap33=1, gap50=1, gap100=1),
          "Trial FPS 0.00", "n/a", "Worst gap 60000.00 ms")
    check(events(frames=0, p50_us=0, p95_us=0, p99_us=0, worst_us=0, duration_us=0),
          "No measured time", absent=("Trial FPS",))
    check(events(frames=8194, p50_us=0, p95_us=0, p99_us=0, lost=1),
          "Data loss", "Between draws  n/a")
    trace(3600, lost=2)
    check(events(lost=2), "Data loss", absent=("Frame trace matches",))
    check(events(), "Data loss", absent=("Frame trace matches",))
    trace(3600)
    check(events().replace("0,dsu,1", "0,dsu,1\n1,detail_limit,8192"), "Trial FPS 60.00",
          absent=("Frame trace matches",))
    check(events().replace("dsu_motor_probes,4", "dsu_motor_probes,0"), "Motor probes 0")
    check(prefix, "Missing stop", absent=("Trial FPS",), failure=True)
    check(events().rsplit("\n", 2)[0] + "\n", "Missing stop", absent=("Trial FPS",), failure=True)
    for broken in (events().rstrip(), events()[:-2], events(p95_us=None), events(lost=-1),
                   events(worst_us=1000), events(p99_us="bad"), events(errors=""),
                   events().replace("trial_done", "unrelated"), events().replace("trial_version,1", "trial_version,2"),
                   events().replace("trial_gap33", "trial_gap50"), events() + "1,stop,0\n"):
        check(broken, "Trial unavailable", absent=("Trial FPS",), failure=True)
    # RC3.3 and older logs have no trial block or motor counter.
    check("elapsed_us,event,value\n0,dsu,1\n95000000,stop,0\n", "Effective FPS",
          absent=("Fixed 60 s trial", "Motor probes"))
    print("Fixed-minute terminal and HTML inspection passed")
