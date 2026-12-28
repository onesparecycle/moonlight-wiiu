# Measuring a GamePad session

Set `overlay = 2` and `logs = 2` in `sd:/wiiu/apps/warpu/warpu.conf`. Stream a repeatable scene with continuous motion for a few minutes, then stop streaming normally before removing the card. Repeat with a single setting changed. Test logging overhead by comparing `logs = 2`, `1` and `0` with the same overlay.

Copy `sd:/wiiu/apps/warpu/logs/` to your computer. From the project root run the following command using Python 3.8 or newer. You can also pass a single session's CSV filename.

```sh
python3 tools/inspect_logs.py /path/to/logs
```

On Windows use `py -3` in place of `python3`. The tool reads local files only. It reports frame pacing, delays, queueing, errors and drops. For controller-to-screen latency, use an external high-speed camera. Client timestamps end when rendering finishes and exclude GamePad radio transmission and LCD response.

## Fixed trial

The first video draw arms a 15-second warm-up. Press **Y** inside Quick controls to reset the origin on the next draw. With a detailed overlay the last row then shows progress. Loss and decoder warnings take priority. Disconnect normally and open **Report** on Home with **Left**. Use **X** for details or **Y** for help. Results live in memory until the next session. Logging at level 1 or 2 also preserves the numeric summary.

A session records `meter_origin` and optional `meter_reset` events. The final events contain `trial_version` (1), the `trial_` fields below, `trial_done` (1) and `stop` (0). The measurement interval starts exactly 15 seconds after the last origin and ends before the 75-second boundary or at the end of playback, whichever comes first. The writer drains pending records separately.

| Field suffix | Reading |
| --- | --- |
| duration_us, frames | Elapsed microseconds and completed video draws. A full window is 60,000,000 microseconds. The GamePad chart groups draws by second. Orange marks at least two draws below the requested rate. |
| p50_us, p95_us, p99_us | Nearest ranks of intervals between consecutive draws inside the window. Fewer than two draws gives no percentile. |
| worst_us, gap33, gap50, gap100 | Longest gap and counts strictly above 33,333, 50,000 and 100,000 microseconds. Include silence at both edges. Threshold counts overlap. |
| drops, errors, trims | Skipped decoded frames, oversized or failed decode submissions and audio queue trims in the window. |
| lost | Session-wide missing telemetry plus invalid samples or interval overflow. Treat any loss as diagnostic only. The meter stores at most 8192 intervals. |

The writer uses fixed storage for intervals, then sorts once on disconnect. The SD frame trace cap leaves the fixed trial available. The [test procedure](../server/trial.md) includes recording an external latency estimate.

## RC3.5 queue readings

The optional events below precede the version 1 trial trailer. They refer to the last measured window, even if the session continued. Missing values are unknown. Each restart clears the window measurements.

- `av_video_mean_us` measures average time between publishing a decoded texture and choosing it for display after the flip wait. `av_audio_mean_us` averages the software queue reported by the audio backend after packet handling. The sound samples have whole-millisecond resolution, reported in microseconds for comparison.
- A full trial can include `av_video_first_us`, `av_video_last_us`, `av_audio_first_us` and `av_audio_last_us`. These are sample means for the first and last ten seconds. A growing queue can explain increasing delay. The two paths have different sampling clocks and omit later hardware stages. Use synchronized click and flash recordings to establish physical A/V offset.
- `av_stale` counts expiry skips at selection. These frames also contribute to display drops. An expiry uses the newer decoded frame only if the previous one is strictly older than `display_age_ms`. An age of zero disables this check. With Auto (`display_age_ms = -1`), expiry uses the current budget described below. With `latest_frame` enabled, the ready queue has only one entry.
- `audio_backend_ax` reports the opened backend. A value of 1 means AX, 0 means SDL. `audio_ax_fallback` identifies an AX setup error. AX underruns, silent frames and resyncs cover the entire session. Check them along with trims and the measured interval.

## Overlay

`overlay = 0` disables the HUD, `1` shows one row and `2` shows all six rows. Figures update approximately once per second. Counts apply to the most recent window. Read the capture over several windows because setup and teardown can include idle time.

| Label | Meaning |
|---|---|
| FPS · DEC · DROP | Completed renders per second, mean successful decode submission time including staging, decoded frames skipped |
| SD | OK for open logs, OFF for disabled, ERR on file errors, CAP after the detailed trace size limit |
| KBPS · PEAK · IDR | Submitted video payload rate, largest compressed frame in KiB, IDR count |
| RX · Q · DEPTH | Mean first-packet to assembly time, mean assembly to decoder submission time, peak pending compressed frames sampled after decode |
| GX2 WAIT · DRAW | Average WHB begin wait and remaining render time through WHB finish, including the overlay |
| AUDIO · PAD | Peak sampled SDL queue in ms, fresh GamePad reads divided by all polls |
| LARGE · ERR · LOG LOSS | Oversized decode units, other decoder failures, telemetry records discarded because the ring was full |

An amber HUD flags a decode error, oversized unit, presentation drop, logging error or sample loss. Long GX2 waits with steady presentation can simply reflect the display refresh. Rising Q and DEPTH warrant inspecting decode timing. Compare larger audio periods if trims persist. First compare frame pacing and drops on a moving scene before attributing lower FPS on an idle desktop to overload.

## CSV files

Each streaming attempt gets a timestamped filename prefix in console time. Numeric elapsed times use a monotonic session clock. No server address, credentials or raw controller states are included. Keep matching files together.

- `logs = 0` disables SD logging.
- `logs = 1` saves `-events.csv` for session settings, connection stages, diagnostics and termination, plus `-summary.csv` for periodic statistics. Use `window_us` to normalize counts. A partial final window is expected. P95 is the nearest rank among up to the latest 256 samples per window.
- `logs = 2` also saves `-frames.csv` up to approximately 32 MiB per session. At the cap, summary and event logging continue. Move old files off the card periodically. The client does not delete logs.

Frame rows use a shared frame number. Decode status 0 means success, 1 means oversized. Status 2 means a decode failure, 3 a deliberate backlog refresh and 4 an accepted input with pending output. Zero host processing time can mean the server supplied no value. The inspector omits such host samples. Complete rows report in microseconds except the explicitly marked millisecond and tenth-millisecond columns. The frame trace permits exact percentiles over the recorded samples. Decoded-to-present time can overlap GX2 wait and draw. Do not add these columns together.

A background writer periodically drains a 2,048-entry ring and flushes about once a second. If it falls behind, the client counts discarded telemetry in `telemetry_lost`. These records differ from the actual presentation drops in `dropped`. An interrupted session can lose recent writes. A frozen display also freezes its overlay because the HUD is rendered with video frames.

## Interpreting transport diagnostics

The events file also records the packet size after Moonlight LAN/WAN selection, requested video socket capacity and the Wii U's readback of SO_RCVBUF if supported. An unsupported readback is recorded as `video_rcvbuf_query_error`. The client continues streaming. The OS can reduce a large request.

- `fec_shards` counts reconstructed data shards. A recovery can still produce a complete frame.
- `unrecoverable_frame` contains a frame number from a failed FEC block. A frame may have multiple blocks.
- `network_dropped` counts sequence gaps reported by the depacketizer. It may overlap the unrecoverable reports, so do not sum them.
- `decode_queue_overflow`, `request_idr` and `waiting_idr` track decoder backpressure and reference recovery. These numeric events are derived from known diagnostic messages in this pinned version of moonlight-common-c.
- `display_drop` records eviction of a decoded texture. With latest-frame mode this can be intentional.
- `stage_failed` and `stage_error` identify a failed start. Stage names are in third_party/moonlight-common-c/src/Connection.c. Compare `terminated`, `control_error` and `video_socket_error` against the host log. Error 5 alone does not establish a codec failure.

Logging starts at a stream attempt. Host lookup and pairing happen earlier and are intentionally excluded. The code only saves specific labels and numbers. Session filenames use the console clock. If SD shows ERR, check free space, write protection and the clock. Host and console time need not agree for elapsed measurements.

## RC2 and later

B cancels Sunshine host operations cooperatively. A slow resolver or socket operation can delay the return to Home. An interrupted pairing attempt gets a short best-effort cleanup unless the system is exiting. If a PIN request lingers, dismiss it on the host. A game launched before cancellation can remain open.

The first returned H.264 picture records output dimensions, stride, status and GX2 pitch. A missing first callback keeps one target reserved until a later callback confirms the destination. An additional missing or inconsistent output flushes pending targets and requests a keyframe. Correlate output_pending, unconfirmed_output, decoder_setup_error and decoder_error_frame with the screen. Validate both 854 × 480 and 1280 × 720 on the console. Record any black screen and revert to RC1 if necessary.

The optional backlog_ms guard triggers only on Sunshine. Three consecutive late P frames must each have two or more other pending frames. The client then requests a reference refresh with a one-second cooldown. Compare logs at zero and 50 ms. The newest-frame switch operates after decode and works independently.

The input worker sends one neutral GamePad report after a 100 ms gap. pad_gap_ms measures delays over 25 ms between fresh reports. The adaptive option temporarily shortens a slower poll interval to 4 ms for 500 ms after activity. An audio_queue_empty observation means SDL had no queued bytes after playback began. It cannot prove a physical underrun. sd_flush_us times explicit periodic flushes on the writer thread and excludes buffered writes elsewhere. Steam now drains audio independently of video.


## Automatic frame age on Wii U

In Feature lab, turn off **Newest frame** and move left from **Off** on
**Frame age** to select **Auto**. Save for this host or apply for one run.
The configuration equivalent is `latest_frame = false` and `display_age_ms = -1`.
Choosing **Off** restores the default FIFO. No Home feedback or server support
is required. Manual values of 1–250 ms still set a fixed limit.

The Wii U starts at 40 ms. Every seven gaps between completed decoder outputs,
a median at or below 21 ms selects 20 ms, a median at or above 26 ms selects
40 ms, and intermediate values keep the previous budget. A gap above 125 ms
or a clock reversal restarts sampling at 40 ms. The event `delivery_budget_us`
records the initial choice and changes. Newest frame takes precedence and
disables this sampling.

After the flip wait, a decoded frame strictly older than the budget is skipped
only when another completed frame is ready. This does not evict decoder-held
surfaces, alter H.264 references or impose a hard bound on latency. With only
one frame ready the renderer always draws it. The thresholds target 30 and
60 fps and are experimental.

For a hardware comparison use the same scene, host, resolution, network and
audio settings. Alternate Off and Auto for three one-minute trials each at
30 and 60 fps. Include a short interruption and verify recovery. Compare
`av_video_mean_us`, `av_stale`, total drops and p99 presentation gaps. A shorter
queue can trade smoothness for freshness. Measure input-to-display latency
separately before claiming an improvement.
