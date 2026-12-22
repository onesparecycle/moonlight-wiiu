#!/usr/bin/env python3
"""Summarize WarpU and Moonlight Wii U telemetry on a desktop (Python 3.8+)."""
import argparse
import csv
import html
import math
from collections import Counter
from pathlib import Path


def rows(path):
    with path.open(newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            raise ValueError(f"{path.name} has no CSV header")
        for row in reader:
            if None in row or None in row.values():
                raise ValueError(f"{path.name} contains a partial CSV row")
            yield row


def percentile(values, q):
    """Nearest-rank percentile, matching the per-window summaries."""
    if not values:
        return None
    ordered = sorted(values)
    return ordered[max(0, math.ceil(q * len(ordered)) - 1)]


def analyze(summary, seconds=None):
    base = summary.name[:-len("-summary.csv")]
    events_path = summary.with_name(base + "-events.csv")
    frames_path = summary.with_name(base + "-frames.csv")
    summary_rows = list(rows(summary))
    trace_start = 0
    trace_end = None
    if seconds:
        # Work on the trailing time span. Keep a partial first bucket in its denominator.
        end = max((int(r["elapsed_us"]) for r in summary_rows), default=0)
        start = max(0, end - seconds * 1_000_000)
        trace_start, trace_end = start, end
        summary_rows = [r for r in summary_rows if int(r["elapsed_us"]) > start]
    counts = Counter()
    duration = active_duration = presented = 0
    peak = audio = pending = 0
    first_present = last_present_end = None
    windows = []
    for row in summary_rows:
        elapsed, window = int(row["elapsed_us"]), int(row["window_us"])
        p = int(row["presented"])
        duration += window
        if int(row["submitted"]) or p:
            active_duration += window
        if p:
            first_present = elapsed - window if first_present is None else first_present
            last_present_end = elapsed
        presented += p
        windows.append({"start": elapsed - window, "end": elapsed, "us": window, "presented": p,
                        "fps": p * 1_000_000 / window if window else 0})
        peak = max(peak, int(row["peak_frame_bytes"]))
        audio = max(audio, int(row["audio_peak_ms"]))
        pending = max(pending, int(row["pending_peak"]))
        for key in ("submitted", "decoded", "presented", "dropped", "oversized", "decoder_errors", "audio_trims", "telemetry_lost"):
            counts[key] += int(row[key])

    events, incidents, leases = {}, Counter(), Counter()
    flush_ms = []
    if events_path.exists():
        for row in rows(events_path):
            name, value = row["event"], int(row["value"])
            events[name] = value
            # The subscription may predate the requested trailing frame window.
            if name in ("dsu_subscribed", "dsu_expired") and value:
                leases[name] += 1
            if int(row["elapsed_us"]) >= trace_start:
                if name in ("audio_queue_empty", "pad_release_ms", "pad_gap_ms",
                            "unconfirmed_output", "backlog_resync_frame"):
                    incidents[name] += 1
                if name == "sd_flush_us":
                    flush_ms.append(value / 1000)
    intervals = []
    stage_samples = {k: [] for k in ("Host processing", "Assembly", "Decoder queue", "Decode", "Decoded to present", "GX2 wait", "Draw")}
    stage_samples["SD flush"] = flush_ms
    if frames_path.exists():
        decoded = {}
        prev = None
        for row in rows(frames_path):
            stamp = int(row["elapsed_us"])
            if stamp < trace_start or (trace_end is not None and stamp > trace_end):
                continue
            frame = row["frame"]
            if row["kind"] == "decode" and row["status"] == "0":
                host = int(row["host_tenth_ms"])
                if host: stage_samples["Host processing"].append(host / 10)
                stage_samples["Assembly"].append(int(row["assembly_ms"]))
                stage_samples["Decoder queue"].append(int(row["queue_ms"]))
                stage_samples["Decode"].append(int(row["decode_us"]) / 1000)
                decoded[frame] = stamp
                if len(decoded) > 1024: decoded = dict(list(decoded.items())[-16:])
            elif row["kind"] == "present":
                if frame in decoded: stage_samples["Decoded to present"].append((stamp - decoded.pop(frame)) / 1000)
                stage_samples["GX2 wait"].append(int(row["gx2_wait_us"]) / 1000)
                stage_samples["Draw"].append(int(row["draw_us"]) / 1000)
                if prev is not None: intervals.append((stamp - prev) / 1000)
                prev = stamp
    nominal_fps = events.get("fps", 60)
    nominal_ms = 1000 / nominal_fps if nominal_fps > 0 else 16.667
    # Low FPS is the inverse of the high-tail frame-time percentile, not a count of the slowest frames.
    p99_ms, p999_ms = percentile(intervals, .99), percentile(intervals, .999)
    result = {"incidents": incidents, "name": base, "duration": duration / 1e6, "presented": presented, "windows": windows,
              "effective_fps": presented / ((last_present_end - first_present) / 1e6) if first_present is not None and last_present_end > first_present else None,
              "active_fps": presented * 1e6 / active_duration if active_duration else None,
              "p1_low": 1000 / p99_ms if p99_ms else None, "p01_low": 1000 / p999_ms if p999_ms else None,
              "intervals": intervals, "stage_samples": stage_samples, "events": events, "counts": counts,
              "peak": peak, "audio": audio, "pending": pending, "nominal_ms": nominal_ms,
              "gaps": sum(x > nominal_ms * 1.5 for x in intervals), "freezes": sum(x > 500 for x in intervals),
              "summary_missing_events": not events_path.exists(), "frames_missing": not frames_path.exists(),
              "telemetry_lost": counts["telemetry_lost"]}
    if events.get("dsu") or events.get("switch_mode"):
        route = "Switch / DSU" if events.get("switch_mode") else "DSU"
        n, expired = leases["dsu_subscribed"], leases["dsu_expired"]
        if events.get("dsu_unavailable"):
            detail = "DSU unavailable. Check the wired LAN, GamePad and UDP 26760."
        elif not n:
            detail = "No DSU subscription recorded. Check the Wii U address and emulator input profile."
        else:
            reports = events.get("dsu_reports")
            sent = "report total missing" if reports is None else f"{reports} reports sent"
            detail = (f"{n} subscription{'s' if n!=1 else ''}, {expired} "
                      f"{'expiry' if expired==1 else 'expiries'}, {sent}. "
                      f"Rejected packets {events.get('dsu_rejected','unknown')}, "
                      f"I/O errors {events.get('dsu_io_errors','unknown')}. Verify input in the game.")
        result["relay"] = f"{route} (whole log) · {detail}"
    # If wait-for-IDR and a later IDR frame are both traced, report only a coarse interval.
    wait_event = events.get("waiting_idr", 0)
    if wait_event and frames_path.exists():
        # Cumulative event values do not contain timestamps in the map above; inspect ordered events.
        ev = list(rows(events_path))
        wait_stamp = next((int(e["elapsed_us"]) for e in ev if e["event"] == "waiting_idr" and int(e["value"]) > 0 and int(e["elapsed_us"]) >= trace_start), None)
        idr_stamp = next((int(r["elapsed_us"]) for r in rows(frames_path) if r["kind"] == "decode" and r["idr"] == "1" and r["status"] == "0" and wait_stamp is not None and int(r["elapsed_us"]) >= wait_stamp), None)
        if wait_stamp is not None and idr_stamp is not None: result["recovery_ms"] = (idr_stamp - wait_stamp) / 1000
    return result


def report(r):
    print(f"\n{r['name']}")
    e, c = r["events"], r["counts"]
    if "relay" in r:
        print("  " + r["relay"])
    if r["summary_missing_events"]: print("  No matching events CSV; session settings and diagnostic events unavailable.")
    else:
        for k in ("stream_error", "stage_failed", "stage_error", "video_socket_error", "control_error", "terminated"):
            if k in e: print(f"  {k} = {e[k]}")
        diagnostics = {k: e[k] for k in e if k.startswith("steam")}
        if diagnostics: print("  Steam events  " + "  ".join(f"{k}={v}" for k, v in diagnostics.items()))
        if "steam" in e: print("  Steam counters reflect bridge-reported drops; they do not prove host/network causality.")
        if "detail_limit" in e: print("  Frame trace reached its size cap; timings cover only the initial part.")
        if "stop" not in e: print("  No clean stop recorded; the final window or buffered writes may be missing.")
    print(f"  Session {r['duration']:.2f} s   submitted {c['submitted']}   decoded {c['decoded']}   presented {c['presented']}")
    if r["effective_fps"] is not None:
        print(f"  Effective FPS {r['effective_fps']:.2f} (presentations / first-to-last presentation span; startup excluded)")
        print(f"  Active-window FPS {r['active_fps']:.2f} (diagnostic only; excludes inactive windows)")
    if r["incidents"]:
        print("  Observations  " + "  ".join(f"{k}={v}" for k, v in sorted(r["incidents"].items())))
    if r["intervals"] and r["p1_low"] and r["p01_low"]:
        print(f"  1% low {r['p1_low']:.2f} FPS; 0.1% low {r['p01_low']:.2f} FPS (inverse nearest-rank p99/p99.9 present interval)")
        print(f"  Present intervals: {len(r['intervals'])}; >1.5x nominal frame time {r['gaps']}; >500 ms freezes {r['freezes']}")
        hist = Counter("<=1.5x" if x <= r["nominal_ms"] * 1.5 else "1.5x–100ms" if x <= 100 else "100–500ms" if x <= 500 else ">500ms" for x in r["intervals"])
        print("  Interval histogram " + "  ".join(f"{k}={hist[k]}" for k in ("<=1.5x", "1.5x–100ms", "100–500ms", ">500ms")))
    if "recovery_ms" in r: print(f"  Keyframe recovery ~{r['recovery_ms']:.1f} ms from first waiting_idr event to traced IDR decode (approximate)")
    if r["frames_missing"]: print("  No matching frames CSV; frame intervals and stage timings unavailable.")
    print(f"  Display drops {c['dropped']}   oversize {c['oversized']}   decoder errors {c['decoder_errors']}   peak audio {r['audio']} ms   audio trims {c['audio_trims']}")
    if c["telemetry_lost"]: print(f"  {c['telemetry_lost']} telemetry samples lost; counts and timings are partial.")
    print("  Stage (ms)               N       p50       p95       p99       max")
    for name, vals in r["stage_samples"].items():
        if vals:
            print(f"  {name:<20}{len(vals):6d}" + "".join(f"{v:10.2f}" for v in (percentile(vals, .5), percentile(vals, .95), percentile(vals, .99), max(vals))))


def write_html(results, target):
    # Inline SVG and text only: no scripts, external assets, raw rows, or absolute paths.
    panels = []
    for r in results:
        bars = []
        maxfps = max([w["fps"] for w in r["windows"]] + [1])
        for i, w in enumerate(r["windows"]):
            h = max(0, min(140, 140 * w["fps"] / maxfps))
            label = html.escape("{:.2f}s: {:.2f} FPS".format(w["start"] / 1e6, w["fps"]))
            bars.append(f'<rect x="{i*8}" y="{150-h:.1f}" width="6" height="{h:.1f}" fill="#3569a8"><title>{label}</title></rect>')
        relay = "<p>" + html.escape(r["relay"]) + "</p>" if "relay" in r else ""
        panels.append(f"<section><h2>{html.escape(r['name'])}</h2>{relay}<p>Effective FPS: {r['effective_fps'] if r['effective_fps'] is not None else 'n/a'} · Presented: {r['presented']} · Gaps: {r['gaps']} · Freezes: {r['freezes']}</p><svg role='img' aria-label='Per-window FPS' viewBox='0 0 {max(1,len(bars)*8)} 160'>{''.join(bars)}<path d='M0 150H{max(1,len(bars)*8)}' stroke='#555'/></svg></section>")
    doc = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Telemetry report</title><style>body{font:16px system-ui;max-width:1000px;margin:2rem auto;padding:0 1rem;color:#222}svg{width:100%;height:auto;background:#f5f7fa}section{margin:2rem 0}</style><h1>Telemetry report</h1><p>Per-summary-window presentation rate. Startup before the first presentation is excluded from effective FPS; inactive time between first and last presentations is included.</p>" + "".join(panels)
    target.write_text(doc, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path, help="logs directory or any one session CSV")
    parser.add_argument("--html", type=Path, metavar="FILE", help="write a self-contained offline HTML graph report")
    parser.add_argument("--seconds", type=int, help="analyze the trailing N seconds (for 60-second comparisons)")
    args = parser.parse_args()
    if args.seconds is not None and args.seconds <= 0: parser.error("--seconds must be positive")
    sessions = sorted(args.path.glob("*-summary.csv")) if args.path.is_dir() else [args.path.with_name(args.path.name.rsplit("-", 1)[0] + "-summary.csv")]
    if not sessions: parser.error("No session summaries found.")
    failed, results = False, []
    for path in sessions:
        try:
            result = analyze(path, args.seconds)
            report(result)
            results.append(result)
        except (OSError, KeyError, ValueError, csv.Error) as e:
            print(f"  Cannot read {path.name} ({e}).")
            failed = True
    if args.html:
        try: write_html(results, args.html)
        except OSError as e:
            print(f"  Cannot write HTML report ({e}).")
            failed = True
    raise SystemExit(1 if failed else 0)


if __name__ == "__main__": main()
