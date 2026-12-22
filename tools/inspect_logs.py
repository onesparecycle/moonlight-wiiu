#!/usr/bin/env python3
"""Read Moonlight Wii U telemetry on a desktop. Requires Python 3.8+."""
import argparse
import csv
import math
from collections import Counter
from pathlib import Path


def rows(path):
    with path.open(newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if None in row or None in row.values():
                raise ValueError(f"{path.name} contains a partial CSV row")
            yield row


def inspect(summary):
    base = summary.name[:-len("-summary.csv")]
    events = summary.with_name(base + "-events.csv")
    frames = summary.with_name(base + "-frames.csv")
    print(f"\n{base}")
    flags = {}
    if events.exists():
        network = Counter()
        for row in rows(events):
            flags[row["event"]] = int(row["value"])
            if row["event"] in ("network_dropped", "fec_shards", "decode_queue_overflow",
                                "request_idr", "waiting_idr"):
                network[row["event"]] += int(row["value"])
            elif row["event"] == "unrecoverable_frame":
                network["unrecoverable_reports"] += 1
        if network:
            print("  Diagnostics  " + "  ".join(f"{k}={v}" for k, v in network.items()))
        settings = ("width", "height", "fps", "bitrate_kbps", "packet_bytes",
                    "input_poll_ms", "audio_period_samples", "audio_limit_ms",
                    "effective_packet_bytes", "video_rcvbuf_request", "video_rcvbuf_bytes",
                    "gamepad_only", "latest_frame", "logs", "overlay", "color_range", "first_packet_ms")
        print("  " + "  ".join(f"{key}={flags[key]}" for key in settings if key in flags))
        for key in ("stream_error", "stage_failed", "stage_error", "video_socket_error", "control_error", "terminated"):
            if key in flags:
                print(f"  {key} = {flags[key]}")
        if flags.get("dsu"):
            subscriptions = ("dsu_motion", "dsu_open", "dsu_subscribed", "dsu_reports",
                             "dsu_rejected", "dsu_io_errors", "dsu_unavailable",
                             "dsu_invalid_host", "dsu_open_error", "dsu_send_error",
                             "dsu_receive_error")
            print("  DSU  " + "  ".join(f"{key}={flags[key]}" for key in subscriptions if key in flags))
            if "dsu_open" in flags and "dsu_subscribed" not in flags:
                print("  No subscription recorded. Check the first DSU server and pad 0.")
        if "stop" not in flags:
            print("  No clean stop recorded. The last window may be missing.")
        if "detail_limit" in flags:
            print("  The frame trace reached its size cap. Frame timings cover the initial part only.")
    else:
        print("  No matching events CSV.")
    counts = Counter()
    duration = active = shown = peak = audio = pending = 0
    for row in rows(summary):
        window = int(row["window_us"])
        duration += window
        if int(row["submitted"]) or int(row["presented"]):
            active += window
            shown += int(row["presented"])
        peak = max(peak, int(row["peak_frame_bytes"]))
        audio = max(audio, int(row["audio_peak_ms"]))
        pending = max(pending, int(row["pending_peak"]))
        for key in ("submitted", "decoded", "presented", "dropped", "oversized",
                    "decoder_errors", "audio_trims", "telemetry_lost"):
            counts[key] += int(row[key])
    print(f"  Session {duration / 1e6:.2f} s   submitted {counts['submitted']}   "
          f"decoded {counts['decoded']}   presented {counts['presented']}")
    if active:
        print(f"  Active windows {shown * 1e6 / active:.2f} FPS   "
              f"largest frame {peak / 1024:.1f} KiB   max pending {pending}")
    print(f"  Display drops {counts['dropped']}   oversize {counts['oversized']}   "
          f"decoder errors {counts['decoder_errors']}   peak audio {audio} ms   "
          f"audio trims {counts['audio_trims']}")
    if counts["telemetry_lost"]:
        print(f"  {counts['telemetry_lost']} telemetry samples lost. Treat counts and timings as partial.")
    if not frames.exists():
        return

    samples = {k: [] for k in ("Host processing", "Assembly", "Decoder queue", "Decode",
                                "Decoded to present", "GX2 wait", "Draw", "Present interval")}
    decoded = {}
    prev = None
    for row in rows(frames):
        stamp = int(row["elapsed_us"])
        frame = row["frame"]
        if row["kind"] == "decode" and row["status"] == "0":
            host = int(row["host_tenth_ms"])
            if host:
                samples["Host processing"].append(host / 10)
            samples["Assembly"].append(int(row["assembly_ms"]))
            samples["Decoder queue"].append(int(row["queue_ms"]))
            samples["Decode"].append(int(row["decode_us"]) / 1000)
            decoded[frame] = stamp
            if len(decoded) > 1024:
                # A dropped decode has no present row. The media pool is tiny.
                decoded = dict(list(decoded.items())[-16:])
        elif row["kind"] == "present":
            if frame in decoded:
                samples["Decoded to present"].append((stamp - decoded.pop(frame)) / 1000)
            samples["GX2 wait"].append(int(row["gx2_wait_us"]) / 1000)
            samples["Draw"].append(int(row["draw_us"]) / 1000)
            if prev is not None:
                samples["Present interval"].append((stamp - prev) / 1000)
            prev = stamp
    print("  Trace in ms              n       p50       p95       p99       max")
    for name, values in samples.items():
        if not values:
            continue
        values.sort()
        quantiles = (values[math.ceil(q * len(values)) - 1] for q in (.50, .95, .99, 1))
        print(f"  {name:<20}{len(values):6d}" + "".join(f"{v:10.2f}" for v in quantiles))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path, help="logs directory or any one session CSV")
    args = parser.parse_args()
    if args.path.is_dir():
        sessions = sorted(args.path.glob("*-summary.csv"))
    else:
        sessions = [args.path.with_name(args.path.name.rsplit("-", 1)[0] + "-summary.csv")]
    if not sessions:
        parser.error("No session summaries found.")
    failed = False
    for path in sessions:
        try:
            inspect(path)
        except (OSError, KeyError, ValueError, csv.Error) as e:
            print(f"  Cannot read {path.name} ({e}).")
            failed = True
    raise SystemExit(1 if failed else 0)


if __name__ == "__main__":
    main()
