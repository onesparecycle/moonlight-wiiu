# Release candidate testing

## RC2

Build the PowerPC binary and verify the embedded executable and metadata using the commands in [README](../README.md). Run `bash tests/rc.sh` from the checkout. Use the dependencies in the [RC1 validation notes](validation.md), plus the system libcurl development files. The tests bind ephemeral loopback ports. They use synthetic media and identities.

The RC2 suite exercises missing, delayed, invalid and matched decoder callbacks, 400,000 texture transitions, rate-limited keyframe requests, stale controller release, empty telemetry windows, interrupted HTTP with a loopback cleanup request, reconnect, failed launch and host-initiated stop. The Steam mock verifies audio continues while the video submit function is blocked. The menu harness renders 340 frames and checks 8,935 labels per pass. The donor checker compares the offline register with the sanitized tracker index.

For a real trial, back up the existing app folder. Use RC2 with the same flat config as RC1. Keep the protocol and source fixed. Run a continuous motion sequence for at least 75 seconds on wired Ethernet with a 60 Hz host. Save a clean disconnect, repeat twice, then change one option at a time. Compare per-window logs and a high-speed camera recording. No hardware FPS, latency, artwork, wake, pairing or stability result has been recorded here.

```sh
python3 tools/inspect_logs.py /path/to/logs --seconds 60 --html report.html
```

The inspector keeps whole summary windows that overlap the interval. Check the duration it prints. Empty windows at the end of playback after the last drawn frame are excluded from effective FPS. Check the graph and termination events separately for a terminal freeze.
