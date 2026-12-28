#!/usr/bin/env python3
"""Summarize WarpU and Moonlight Wii U telemetry on a desktop (Python 3.8+)."""
import argparse
import csv
import html
import math
from collections import Counter
from pathlib import Path


def rows(path, allow_partial=False):
    with path.open(newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames:
            raise ValueError(f"{path.name} has no CSV header")
        for row in reader:
            if not allow_partial and (None in row or None in row.values()):
                raise ValueError(f"{path.name} contains a partial CSV row")
            yield row


def percentile(values, q):
    """Nearest-rank percentile, matching the per-window summaries."""
    if not values:
        return None
    ordered = sorted(values)
    return ordered[max(0, math.ceil(q * len(ordered)) - 1)]


TRIAL_US = 60_000_000
TRIAL_MAX_INTERVALS = 8192
GAP_LIMITS = (("gap33", 33333), ("gap50", 50000), ("gap100", 100000))
TRIAL_FIELDS = ("duration_us", "frames", "p50_us", "p95_us", "p99_us", "worst_us",
                "gap33", "gap50", "gap100", "drops", "errors", "trims", "lost")


def read_trial(path, events, trailer, malformed):
    """Validate the final events as a single record, independent of --seconds."""
    if not trailer and not malformed and not ({"meter_origin", "meter_reset"} & events.keys()):
        return None  # Older client.
    if malformed:
        return {"error": "Corrupt trial row."}
    if "stop" not in events:
        return {"error": "Missing stop marker."}
    if not trailer or events.get("trial_version") != 1:
        return {"error": "Missing or unsupported trial version."}
    if (trailer[0] != "trial_version" or trailer[-2:] != ["trial_done", "stop"]
            or events.get("trial_done") != 1 or events["stop"] != 0
            or sorted(trailer[1:-2]) != sorted("trial_" + k for k in TRIAL_FIELDS)):
        return {"error": "Incomplete or out-of-order trial fields."}
    # The SD writer always terminates stop with a newline.
    with path.open("rb") as f:
        f.seek(-1, 2)
        if f.read(1) != b"\n":
            return {"error": "Truncated stop marker."}
    t = {k: events["trial_" + k] for k in TRIAL_FIELDS}
    d, n, worst = t["duration_us"], t["frames"], t["worst_us"]
    if (not all(0 <= v <= 2_147_483_647 for v in t.values())
            or not t["p50_us"] <= t["p95_us"] <= t["p99_us"] <= worst <= d <= TRIAL_US
            or not t["gap100"] <= t["gap50"] <= t["gap33"] <= n + 1
            or (not d and n) or (n < 2 and t["p99_us"])
            or (n - 1 > TRIAL_MAX_INTERVALS and not t["lost"])
            or worst * (n + 1) < d
            or any(bool(t[key]) != (worst > limit) for key, limit in GAP_LIMITS)):
        return {"error": "Inconsistent trial values."}
    return t


def check_trace(t, start, stamps):
    """Recompute draw timing only. Use integer nearest ranks as in trial_meter.h."""
    if len(stamps) != t["frames"]:
        return False
    bounds = [start, *stamps, start + TRIAL_US]
    gaps = [b - a for a, b in zip(bounds, bounds[1:])]
    intervals = sorted(gaps[1:-1])
    return (min(gaps) >= 0 and max(gaps) == t["worst_us"]
            and all((intervals[(len(intervals) * q - 1) // 100] if intervals else 0)
                    == t[f"p{q}_us"] for q in (50, 95, 99))
            and all(sum(x > limit for x in gaps) == t[key] for key, limit in GAP_LIMITS))


def trial_lines(t):
    if not t:
        return []
    lines = ["Fixed 60 s trial (15 s warm-up, independent of summary window selection)"]
    if "error" in t:
        return lines + ["Trial unavailable. " + t["error"]]
    d, n = t["duration_us"], t["frames"]
    if t["loss"]:
        lines.append(f"Data loss ({t['loss']} samples). Diagnostic only.")
    if not d:
        return lines + ["No measured time. The trial stopped before measurement began."]
    if d < TRIAL_US:
        lines.append("Short run. Diagnostic only.")
    if "check" in t:
        lines.append(t["check"])
    duration = f"{d / 1e6:.6f}".rstrip("0").rstrip(".")
    lines.append(f"Trial FPS {n * 1e6 / d:.2f} ({n} draws in {duration} s including stalls)")
    quantiles = "n/a"
    if 1 <= n - 1 <= TRIAL_MAX_INTERVALS:
        quantiles = " · ".join(f"p{q} {t[f'p{q}_us'] / 1000:.2f} ms" for q in (50, 95, 99))
    lines.append("Between draws  " + quantiles)
    lines.append(f"Worst gap {t['worst_us'] / 1000:.2f} ms (edges included) · "
                 f"Gaps over 33.333 / 50 / 100 ms including edges  {t['gap33']} / {t['gap50']} / {t['gap100']}")
    lines.append(f"Drops {t['drops']} · oversize or decoder errors {t['errors']} · audio trims {t['trims']}")
    return lines


def color_lines(e):
    """Use only the last recorded decoder selection. A request is not evidence."""
    if "effective_levels" not in e and "effective_matrix" not in e:
        return []
    sources = {0: "host request", 1: "H.264 VUI", 2: "manual", 3: "Steam fallback", 4: "last valid VUI", 5: "Steam StartVideoData"}
    levels = {1: "limited", 2: "full", 3: "RC3.9 legacy"}
    matrices = {0: "legacy", 1: "BT.601", 2: "BT.709"}
    parts = []
    for field, names in (("levels", levels), ("matrix", matrices)):
        label = names.get(e.get("effective_" + field), "unknown")
        source = sources.get(e.get(field + "_source"), "unknown source")
        parts.append(f"{label} ({source})")
    result = ["Last decoded SDR conversion · " + " · ".join(parts)]
    if e.get("chroma_filter") in (0, 1, 2):
        result.append("Configured chroma (excluding previews) · " + ("point", "bilinear", "adaptive")[e["chroma_filter"]])
    fields = ("steam_space","vui_primaries","vui_transfer","chroma_top","chroma_bottom")
    seen = [f"{key}={e[key]}" for key in fields if key in e]
    if seen:
        result.append("Last signaled values · " + " · ".join(seen))
    if e.get("matrix_source") == 0:
        result.append("Matrix unconfirmed. Compare BT.601 and BT.709 with the host color chart.")
    if e.get("matrix_source") == 1 and e.get("color_space") in (0, 1) and e.get("effective_matrix") != e["color_space"] + 1:
        result.append("Stream matrix differs from the request. Using H.264 VUI.")
    if e.get("color_range") in (0, 1):
        wanted = e["color_range"] + 1
        if e.get("effective_levels") in (1, 2) and e["effective_levels"] != wanted:
            result.append(f"Levels differ from the {levels[wanted]} range requested from Sunshine.")
    return result


def queue_lines(r):
    """Report each queue independently. Absent event values stay unknown."""
    e, t = r["events"], r["trial"]
    lines = []
    if e.get("fps")==60 and "slow_run_60" in e and "missed_peak_60" in e:
        lines.append(f"Longest run of intervals >=25 ms: {e['slow_run_60']}. Peak estimated missed slots: {e['missed_peak_60']}.")
    if t and "error" not in t and t["duration_us"]:
        for stream in ("video", "audio"):
            key = "av_" + stream + "_"
            if key + "mean_us" not in e:
                continue
            line = f"{stream.title()} queue mean {e[key+'mean_us']/1000:.2f} ms"
            first, last = e.get(key+"first_us"), e.get(key+"last_us")
            if t["duration_us"] == TRIAL_US:
                if first is not None:
                    line += f" · first 10 s {first/1000:.2f} ms"
                if last is not None:
                    line += f" · last 10 s {last/1000:.2f} ms"
                if first is not None and last is not None:
                    line += f" · change {(last-first)/1000:+.2f} ms"
            lines.append(line)
        if lines:
            lines.append("Video waits from decode output through the GX2 flip wait. Audio samples the software queue in whole milliseconds. Physical A/V sync requires an external measurement.")
        if "av_stale" in e:
            lines.append(f"Age evictions {e['av_stale']} during the trial")
    if e.get("display_age_ms") == -1:
        if e.get("latest_frame"):
            lines.append("Auto age disabled by Newest frame")
        else:
            budget = e.get("delivery_budget_us")
            lines.append("Auto age" + (f" · last budget {budget/1000:g} ms" if budget else ""))
    elif "display_age_ms" in e:
        lines.append(f"Age limit {e['display_age_ms']} ms (0 disables age eviction)")
    if "audio_backend_ax" in e:
        lines.append("Audio renderer " + {0:"SDL", 1:"AX"}.get(e["audio_backend_ax"], "unknown"))
    if "audio_ax_fallback" in e:
        code = e["audio_ax_fallback"]
        why = {1:"format", 2:"renderer", 3:"voice pair", 4:"routing", 5:"callback"}.get(code, "unknown")
        lines.append(f"AX fallback {code} ({why}). Check the selected renderer.")
    if "audio_ax_initial_ms" in e:
        cap = f"AX initial queue limit {e['audio_ax_initial_ms']} ms"
        if "audio_limit_ms" in e:
            cap += f" · final {e['audio_limit_ms']} ms"
        lines.append(cap)
    details = []
    if "audio_ax_underruns" in e:
        details.append(f"underruns {e['audio_ax_underruns']}")
    if "audio_ax_silent_frames" in e:
        details.append(f"inserted silence {e['audio_ax_silent_frames']/48:.2f} ms")
    if "audio_ax_resyncs" in e:
        details.append(f"resyncs {e['audio_ax_resyncs']}")
    if details:
        lines.append("AX (whole session) · " + " · ".join(details))
    return lines


def analyze(summary, seconds=None):
    base = summary.name[:-len("-summary.csv")]
    events_path = summary.with_name(base + "-events.csv")
    frames_path = summary.with_name(base + "-frames.csv")
    summary_rows = list(rows(summary))
    whole_presented = sum(int(r["presented"]) for r in summary_rows)
    whole_loss = sum(int(r["telemetry_lost"]) for r in summary_rows)
    whole_end = int(summary_rows[-1]["elapsed_us"]) if summary_rows else None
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
    trailer = []
    malformed = False
    trial_start = wait_stamp = stop_stamp = None
    if events_path.exists():
        for row in rows(events_path, allow_partial=True):
            name = row["event"] or ""
            if trailer or name.startswith("trial_"):
                if "stop" in events or name in events or len(trailer) >= len(TRIAL_FIELDS) + 3:
                    malformed = True
                    continue
                trailer.append(name)
            try:
                if None in row or None in row.values():
                    raise ValueError(f"{events_path.name} contains a partial CSV row")
                if trailer and not all(s.isascii() and s.isdigit() for s in (row["elapsed_us"], row["value"])):
                    raise ValueError("Invalid trial event")
                stamp, value = int(row["elapsed_us"]), int(row["value"])
            except ValueError:
                if not trailer:
                    raise
                malformed = True
                continue
            if name == "meter_reset":
                trial_start = None
            if name == "meter_origin" and value == 1:
                trial_start = stamp + 15_000_000
            if name == "stop":
                stop_stamp = stamp
            events[name] = value
            # The subscription may predate the requested trailing frame window.
            if name in ("dsu_subscribed", "dsu_expired") and value:
                leases[name] += 1
            if stamp >= trace_start:
                if name == "waiting_idr" and value > 0 and wait_stamp is None:
                    wait_stamp = stamp
                if name in ("audio_queue_empty", "pad_release_ms", "pad_gap_ms",
                            "unconfirmed_output", "backlog_resync_frame"):
                    incidents[name] += 1
                if name == "sd_flush_us":
                    flush_ms.append(value / 1000)
    trial = read_trial(events_path, events, trailer, malformed)
    verify = False
    if trial and "error" not in trial:
        trial["loss"] = max(whole_loss, trial["lost"])
        verify = (trial["duration_us"] == TRIAL_US and not trial["loss"]
                  and trial_start is not None and "detail_limit" not in events)
    stamps, seen, saw_origin = [], 0, False
    intervals = []
    stage_samples = {k: [] for k in ("Host processing", "Assembly", "Decoder queue", "Decode", "Decoded to present", "GX2 wait", "Draw")}
    stage_samples["SD flush"] = flush_ms
    if frames_path.exists():
        decoded = {}
        prev = None
        for row in rows(frames_path):
            stamp = int(row["elapsed_us"])
            if verify and row["kind"] == "present":
                seen += 1
                if stamp + 15_000_000 == trial_start:
                    saw_origin = True
                if trial_start <= stamp < trial_start + TRIAL_US and len(stamps) <= trial["frames"]:
                    stamps.append(stamp)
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
        if verify:
            if (not saw_origin or seen != whole_presented or whole_end != stop_stamp
                    or stop_stamp < trial_start + TRIAL_US):
                trial["check"] = "Frame trace incomplete or mismatched. Draw timing not cross-checked."
            elif check_trace(trial, trial_start, stamps):
                trial["check"] = "Frame trace matches trial draw timing."
            else:
                trial["check"] = "Frame trace disagrees with trial timing. Diagnostic only."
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
    result["trial"] = trial
    if events.get("dsu") or events.get("switch_mode") or "dsu_motor_probes" in events:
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
        if "dsu_motor_probes" in events:
            detail += f" Motor probes {events['dsu_motor_probes']} (no rumble response)."
        result["relay"] = f"{route} (whole log) · {detail}"
    # If wait-for-IDR and a later IDR frame are both traced, report only a coarse interval.
    wait_event = events.get("waiting_idr", 0)
    if wait_event and frames_path.exists() and wait_stamp is not None:
        idr_stamp = next((int(r["elapsed_us"]) for r in rows(frames_path) if r["kind"] == "decode" and r["idr"] == "1" and r["status"] == "0" and int(r["elapsed_us"]) >= wait_stamp), None)
        if idr_stamp is not None: result["recovery_ms"] = (idr_stamp - wait_stamp) / 1000
    return result


def report(r):
    print(f"\n{r['name']}")
    e, c = r["events"], r["counts"]
    if "relay" in r:
        print("  " + r["relay"])
    for line in trial_lines(r["trial"]) + queue_lines(r) + color_lines(e):
        print("  " + line)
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
    if r["frames_missing"]: print("  No matching frames CSV. Per-frame trace and stage timings unavailable.")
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
        relay += "".join("<p>" + html.escape(line) + "</p>" for line in color_lines(r["events"]))
        lines = trial_lines(r["trial"])
        queues = queue_lines(r)
        if queues:
            lines.extend(queues if lines else ["Audio and video queues"] + queues)
        trial = ""
        if lines:
            trial = ("<h3>" + html.escape(lines[0]) + "</h3><p>" +
                     "<br>".join(map(html.escape, lines[1:])) + "</p><h3>Summary windows</h3>")
        panels.append(f"<section><h2>{html.escape(r['name'])}</h2>{relay}{trial}<p>Effective FPS: {r['effective_fps'] if r['effective_fps'] is not None else 'n/a'} · Presented: {r['presented']} · Gaps: {r['gaps']} · Freezes: {r['freezes']}</p><svg role='img' aria-label='Per-window FPS' viewBox='0 0 {max(1,len(bars)*8)} 160'>{''.join(bars)}<path d='M0 150H{max(1,len(bars)*8)}' stroke='#555'/></svg></section>")
    doc = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Telemetry report</title><style>body{font:16px system-ui;max-width:1000px;margin:2rem auto;padding:0 1rem;color:#222}svg{width:100%;height:auto;background:#f5f7fa}section{margin:2rem 0}</style><h1>Telemetry report</h1><p>Per-summary-window presentation rate. Startup before the first presentation is excluded from effective FPS; inactive time between first and last presentations is included.</p>" + "".join(panels)
    target.write_text(doc, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path, help="logs directory or any one session CSV")
    parser.add_argument("--html", type=Path, metavar="FILE", help="write a self-contained offline HTML graph report")
    parser.add_argument("--seconds", type=int, help="limit summary and trace diagnostics to the trailing N seconds. The fixed trial is unchanged")
    args = parser.parse_args()
    if args.seconds is not None and args.seconds <= 0: parser.error("--seconds must be positive")
    sessions = sorted(args.path.glob("*-summary.csv")) if args.path.is_dir() else [args.path.with_name(args.path.name.rsplit("-", 1)[0] + "-summary.csv")]
    if not sessions: parser.error("No session summaries found.")
    failed, results = False, []
    for path in sessions:
        try:
            result = analyze(path, args.seconds)
            report(result)
            if result["trial"] and "error" in result["trial"]:
                failed = True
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
