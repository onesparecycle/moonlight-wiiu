# Measure the stream and recover from failures

For a first run, open the [motion chart and trial comparison](trial.md). Watch the host counter while the bar moves, then compare the Wii U logs with the host measurements. Use the same game scene for a second trial to include the cost of running the game.

## A repeatable 75-second trial

1. Record the OS, Sunshine build, GPU and actual encoder, source display mode, WarpU build, input route and stream settings. Pick a repeatable scene with continuous motion. A static desktop can produce misleading averages.
2. Use the same game save or scrolling sequence in every run. On the Wii U keep `overlay = 2` and `logs = 2`. Confirm **SD OK** and check that all corners of the picture are visible. Check left and right sound and a button release.
3. Once the scene is moving, press and release **L + R + Plus**, then press **Y** to start a fresh trial. Allow 15 seconds for warm-up and 60 seconds for the sample. Wait for **Test complete** and disconnect cleanly. Copy the matching summary, frames and events CSVs from `sd:/wiiu/apps/warpu/logs/` to a new folder for this run. Run the inspector from the kit root or the SD package's Desktop folder. On Windows use `py -3` in place of `python3`.

```sh
python3 tools/inspect_logs.py /path/to/one-run --seconds 60 --html report.html
```

4. Repeat three times before changing anything. Compare the time windows, effective FPS, p95 and p99 intervals, worst gap, drops, decode timing, audio behavior and log loss. The inspector reports the fixed trial separately. Its `--seconds 60` summary looks back from the end of the session and can include time spent in the quick panel after the trial. Use the fixed trial figures or Compare for matched 60-second windows. The analyzer can exclude terminal idle time, so inspect the end of the session and the final event separately. Keep the raw data locally.
5. Aim for at least 59.5 completed draws per second on steady motion, no disconnects, decoder errors or missing telemetry, and fewer than 0.1% display evictions on the baseline. These are engineering targets. The GamePad LCD can show different timing. Confirm a promising result for 15 minutes and two reconnects.

## Where to look first

| Observation | First check | Change one thing |
| --- | --- | --- |
| No computer appears | Confirm Sunshine is running, both devices use the same subnet, the host is awake and multicast is allowed | Try a numeric IP. If it works, troubleshoot Bonjour. |
| Pairing works but launch fails | Confirm the exact title in Sunshine Applications and the account that can run it | Try Desktop and open the game locally. Check capture permissions and app paths. |
| The previous game resumes | Sunshine still has an active session | Save progress and exit the old app. Re-select the desired profile. |
| Black frame or wrong display | Compare the chosen adapter and monitor with the host's capture log | Try a single active SDR display and Auto encoding. |
| Input fails, video works | Separate host virtual pad support from a DSU subscription | On Windows check joy.cpl for Direct. For DSU check pad 0 and `dsu_subscribed`. On Mac check Virtual HID Broker and the virtual Xbox controller in Steam or the game. |
| Sound missing or doubled | Check which device is actually captured | Use one stereo output and test each channel. Restore the default device before testing a virtual sink. |
| Frame bursts followed by loss | Compare PEAK, RX, FEC and unrecovered frames with the timestamp of visible damage | Reduce 3500 to 3000 kbps once. On AMD compare `amd_rc = cbr` separately. |
| Packet loss persists on a special network | Check for an actual path MTU problem | Compare 1392 with 1024 bytes at the same bitrate. Return to 1392 if the change does not help. |
| Q and DEPTH climb while RX stays flat | Check decoder errors and the host's H.264 mode | Keep 854 × 480. Compare 60 FPS with a short 30 FPS diagnostic run. |
| DEC is stable but GX2 WAIT or DRAW spikes | Inspect display evictions and SD status | Try `gamepad_only = true`. The television should go dark during play and return for menus. |
| Hitches coincide with SD errors or LOG LOSS | Confirm a clean stop and free space | Repeat with `logs = 1` and the same overlay. Per-frame statistics require level 2. |
| Audio trims, crackles or drifts | Start from 1024 samples and 60 ms | Restore one prior value. Avoid reducing period and queue together. |

## Latency after stability

Keep the balanced preset as a control. Compare `latest_frame = true` alone, then try `input_poll_ms = 4` alone, then `audio_samples = 512` and `audio_queue_ms = 40` in separate steps. Revert each unsuccessful change. The bundled gamepad-fast preset combines several changes and is best saved for the final comparison.

Frame rate cannot tell you button-to-screen delay. Film a button and its visible response at 240 FPS if possible. Count from the first visible button movement to the first changed pixels. Each camera frame spans roughly 4.17 ms. Use the same action and framing for at least ten repeats, ideally twenty. Report the median and the slow tail separately. If the host display and GamePad are both in frame, the difference between their first changed frames estimates relative display delay. It excludes time before the host draws.

## Rollback

End the game normally and stop the stream. Close Sunshine, restore the backed-up host settings and application list, then restart the same installation. Restore the saved `warpu.conf` with WarpU closed. Keep your existing pairing files together. Re-test Desktop and the original controller path before reintroducing a custom app. Reset any temporary display, sleep, audio and game frame-cap changes.
