# Live diagnostics on your LAN

Follow WarpU's menus and stream performance from a computer on the same trusted private IPv4 subnet. You need the GamePad and Python 3.8 or newer. The client uses only the standard library. Live is off at startup.

## Start a session

1. From Home press **Down**, then **ZR**. **Inspect only** is the default. Press Left or Right to select a different mode before starting.
2. For optional push recording, press **Y** while access is off and check for **Telemetry up to 1 Hz**. Press **X** to enable Live. In Full WarpU test, review the target PC and press **A** to confirm. Read the console IP address and temporary code on the GamePad. Keep the code out of screenshots, recordings, shell commands and issue reports.
3. In the project folder run one command below, replacing the example IP with the console's. Enter the code at the hidden prompt. Press **B twice** on the GamePad to hide the code and return to Home. Diagnostics stay active.
4. To stop, reopen the panel and press **Y**. Closing the computer client alone leaves the service active. Each session expires after ten minutes and restarting generates a fresh code.

```sh
python3 tools/warpu_live.py 192.168.1.25
python3 tools/warpu_live.py 192.168.1.25 --watch --log run-01.jsonl
python3 tools/warpu_live.py 192.168.1.25 --follow --log run-02.jsonl
python3 tools/warpu_live.py 192.168.1.25 --interactive
python3 tools/warpu_live.py 192.168.1.25 --stdin
```

The first command reads one snapshot. Watch waits half a second between polls. Press Ctrl+C to finish. Logs are optional and created at a new local path. Keep them private and review them before sharing.

## What each mode allows

The GamePad sets the permission level when the session opens. The computer cannot raise it. To change it, stop Live on the GamePad, choose a mode and start a fresh session. The ten-minute limit applies to all modes. Anyone with the current code on the same subnet can use the enabled actions, so prefer the lowest mode that meets your needs.

| Mode | Allowed scope |
|---|---|
| 0 · Inspect only | Read a redacted snapshot. Menu and test commands are denied. Use this for ordinary recording. |
| 1 · Inspect and navigate menus | Also open supported pages from Home and adjust a temporary settings draft. Applying, saving and launching still require the console. |
| 2 · Full WarpU test | Also request diagnostics, temporary changes and test sessions on the selected, paired Sunshine Desktop. Only enable this if you are comfortable with the computer starting that stream. |

Full test adds `apply`, `start`, `stop`, `restore`, `measure`, `smooth`, `response`, `quality`, `inspect`, `probe`, `results` and `testpad`. An active owned test also supports the fixed [optical lab commands](autolab.md). These are requests to WarpU's test workflow. Each request still needs approval from the current application state. The test mode cannot save changes to real profiles, force a host game to quit, or select arbitrary applications. With separate **ZL** confirmation on the Full test screen, the paired computer may also request up to 12 X pulses in an owned Desktop trial. Close games and applications that listen for controller buttons first. **A** authorizes tests without synthetic input. It provides no file service, shell or general controller injection.

## Record automatically with `--follow`

In any mode, a computer can subscribe only if you separately enabled telemetry with **Y** before opening Live. That permission alone sends nothing. Start `--follow` to request delivery to the requesting computer. Enabling this option grants no extra control over the console.

The console sends the latest redacted snapshot at most once per second. It skips samples when busy, while waiting for timing data or when playback is under pressure. No missed updates are queued or sent again. This can hide precisely the moments when playback stalls. Use `--watch` or the console's SD logs when investigating dropouts. The client records a gap when a push sequence number is skipped or three seconds pass without telemetry.

One subscriber can run alongside one ordinary client, such as a QA run or interactive session. The subscription belongs to the requesting IP address and UDP port. The client renews it every 15 seconds without polling for individual samples. Ctrl+C requests an immediate unsubscribe. If the client disappears, the lease expires after 30 seconds. Wait for expiry before moving the recorder to another socket. Ending Live with **Y** on the active panel stops both access and telemetry.

## Try a draft from Home

Choose mode 1 for this check. In interactive mode type `lab` and press Enter. Try `down` to change the focused setting or `right` to adjust its draft value. Use `b` to discard the draft. The console decides which actions are allowed.

| Where | Commands |
|---|---|
| Anywhere in an active session | `status` reads a snapshot. `exit` closes the interactive client. |
| Home in navigation mode | `settings`, `lab`, `report`, `help`, `doctor`, `games` open a page. Games needs a configured computer. |
| A page opened through Live | `up`, `down`, `left`, `right`, `l`, `r`, `x`, `y`, `b` depend on the page. A command can be accepted without changing the selection. |

**Local controls take priority.** A button press or tap on the console takes ownership of the page, including any pending draft. To continue from the computer, return to Home on the GamePad and reopen the page through Live. You can still inspect a locally opened page. In the first two modes, streaming is read-only.

## Read a recording

Open [server/live.html](../server/live.html) locally in your browser and choose the JSONL file written by `--log`. The offline viewer needs no connection to the console. It accepts a file up to 2 MiB and 8,192 records. Its demo uses synthetic data. Repeated polls of the same media window share a chart bar. Gaps in the recording do not count as zero-FPS seconds.

Enable the overlay or SD logging on the Wii U before starting playback to collect media statistics. The CLI's `--log` saves replies on your computer independently. Each media window covers roughly one second. A zero window means no measurement is available yet. Use a moving scene and compare several consecutive windows.

| Field | Meaning |
|---|---|
| `ms`, `screen`, `control` | Milliseconds since opening Live, current screen, and whether navigation mode is enabled. |
| `focus`, `key`, `value` | Zero-based selection or −1. Feature lab also reports the selected configuration key and numeric draft value. |
| `blocked`, `note` | First blocking lab row or −1. The selected row's note is 0 for none, 1 for guidance or 2 for a conflict. |
| `target_fps`, `kbps`, `fps` | Requested frame rate and video bitrate, then measured frames drawn per second. |
| `window`, `trial_s` | Media window index and trial seconds including 15 seconds of warmup. −1 means waiting for video and −2 means the trial is off. |
| `decode_us`, `p95_us`, `draw_us` | Mean and 95th-percentile decode time, then mean draw time, in microseconds. |
| `queue_us`, `audio_ms` | Mean pre-decode queue wait in microseconds and peak queued audio in milliseconds. Neither measures end-to-end latency. |
| `drops`, `errors`, `loss` | Display drops, decoder errors and dropped telemetry samples. Network packet loss is outside this counter. |

## Automation and timeouts

For automation, `--stdin` reads one JSON object per line, for example `{"action":"lab"}`. Each successful exchange prints an object with `action`, `accepted` and `snapshot`. A successful navigation triggers a separate status request for the new screen. An error produces an `error` field. On systems with inherited descriptors, `--code-fd N` can read a single code line from a separate private pipe. Avoid passing codes in arguments, environment variables or JSONL input.

Host lookup, pairing and game launch can temporarily pause replies. Each ordinary request waits up to 1.5 seconds. Watch records timeouts and continues with fresh status requests until ten consecutive misses. A reply resets that count. Follow allows four seconds for initial contact and thirty seconds for a subsequent signed acknowledgement or push. If collection stops, check the session, code and subnet, then restart with a new log filename. Navigation commands are never retried automatically. Check the current screen before repeating one because the action may already have taken effect.

## Transport and tests

Only the selected local IPv4 address listens on UDP 48963. Both addresses must be usable members of the same RFC 1918 subnet. Never forward this port. Requests and replies are authenticated with HMAC-SHA256 using the fresh 128-bit session key. Traffic is **not encrypted**. Anyone observing the LAN could see the redacted status and action names. Anyone with the displayed code can use the enabled mode.

Ordinary requests contain `WQ1`, an increasing unsigned 64-bit big-endian sequence number, a lowercase command and a 32-byte HMAC over the preceding bytes. The reply contains `WR1`, the same sequence, one byte indicating acceptance (0 or 1), a pre-action UTF-8 JSON object up to 650 bytes and its HMAC. Old or unauthenticated requests are ignored. Each tick reads at most four packets and answers at most one.

Subscription management uses the same packet layout with `WF1` for `follow` or `unfollow`, `WA1` for the acknowledgement, and an empty JSON object. Signed message types and independent sequence checks isolate subscription and ordinary traffic. A pushed datagram contains `WP1`, a session-wide 64-bit push sequence, the latest 64-bit follow request number, the JSON object and its HMAC. The maximum push payload is 701 bytes. Renewals and resubscription preserve the push sequence and rate limit. The client writes valid pushes as `status` rows for the same offline viewer.

Run `sh tests/live/run.sh` with `MBEDTLS_DIR` pointing to a native mbedTLS build containing `include/` and `library/libmbedcrypto.a`. The test uses a loopback-only fixture and the real transport. The console build excludes the test exception for loopback. On hardware, verify monitor mode rejects navigation, local input takes priority, the panel stops the listener and an expired code no longer works.

## Cost and separate consent

Before starting, press Y to opt in to telemetry. For **Full WarpU test**, connect to a paired Sunshine Desktop and press X, review the selected computer and confirm with A. Local input inside an automated settings draft cancels that draft. A manual disconnect in a QA stream also revokes access. Use [the test driver](qa.md) for controlled repetitions.

One push carries at most 650 bytes of JSON plus 51 bytes for its header, subscription token and authentication. Control traffic, renewal and network overhead are separate. The low-priority worker sends only the newest available state. It skips during frame loss, decoder pressure or lost telemetry. The cumulative `pressure_windows` and `max_pressure_p95_us` counters survive these gaps within the session. See [the comparison procedure](rc39.md#bound-the-cost-of-diagnostics). The subscription budget says nothing about display latency.
