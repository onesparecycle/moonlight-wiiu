# Wired GamePad test plan through RC3.2

## First run

Connect the Wii U using the official Ethernet adapter. Wire the host if possible and keep the GamePad near the console. The console still sends video to the handheld wirelessly. Use the same game save or continuously scrolling scene for every run. A static desktop can repeat frames and distort rate comparisons.

Use SDR at 1280 × 720 or 1920 × 1080 on the host. Start at 60 Hz with a game that sustains 60 FPS. Leave Sunshine's timeout and FEC at defaults. The Wii U advertises H.264 only. Keep the stream at 854 × 480, 60 FPS, 3500 kbps, 1392 bytes and stereo. Check SD OK and live counters. Disconnect after a minute, reconnect twice, then run a longer scene. Save the CSV triplet after each run. Record the OS, host encoder, game, any artifacts and approximate incident time separately.

| Server | First test |
|---|---|
| Windows 10/11 NVIDIA | Desktop Duplication, NVENC P1, quarter-resolution two-pass, VBV increase 0 |
| Windows 10/11 AMD | Desktop Duplication, AMF ultra-low-latency, preanalysis off. Compare default latency VBR against CBR if frame peaks correlate with losses. |
| Windows Intel | DDX, Quick Sync medium preset |
| Apple Silicon M1 or M5 | VideoToolbox real-time, SDR, confirm hardware encoding. Verify virtual controller support in the installed Sunshine build before troubleshooting the Wii U buttons. Use a controller attached to the Mac as a video-only control. |

Check the negotiated codec and capture path in the host logs. Do not equate FPS with input latency. Film the same response on the host, TV in game mode and GamePad at 240 FPS for relative delay. Record physical button presses and the screen together to measure the full path.

## Host setup checks

Use the [Sunshine configuration reference](https://docs.lizardbyte.dev/projects/sunshine/master/md_docs_2configuration.html) and the [setup guide](https://docs.lizardbyte.dev/projects/sunshine/master/md_docs_2getting__started.html) matching the installed version. Record the version and encoder from the first session log.

- **Windows 10 and 11.** Choose the monitor attached to the encoding GPU, use SDR and start with a 60 Hz desktop. Confirm the capture and hardware encoder in the host log. Check virtual input in Sunshine and verify one controller in joy.cpl after connecting. Older releases require ViGEmBus. Avoid forwarding the same GamePad through a second driver or DSU at the same time. If pressing HOME opens the Windows overlay, use L + R + Minus to end the stream.
- **Apple Silicon M1 and M5.** Start with the arm64 build, VideoToolbox and vt_realtime enabled. Select a 60 Hz display mode and grant the capture and input permissions requested by the installed version. Use the same stream settings on both chips. On an M1, compare a 720p source with 1080p only if the host misses its frame budget. On an M5, verify that a high-refresh desktop is not causing uneven capture. A faster host alone cannot shorten the final console-to-GamePad hop.
- **macOS input and audio depend on the Sunshine version.** The [older release guide](https://docs.lizardbyte.dev/projects/sunshine/v2026.214.224301/md_docs_2getting__started.html) describes unsupported gamepads and loopback audio. The development guide describes the Virtual HID Broker and native system audio on macOS 14 and later. When available, check Troubleshooting → Virtual Input and start with a blank Audio Sink. Otherwise use a controller connected to the Mac or DSU for compatible emulators. Confirm sound with a known stereo source. Localaudio requests playback on the host as well.
- **Disconnects.** Keep the documented 10,000 ms ping timeout as the control. A longer timeout just delays how soon the host gives up. It cannot recover dropped video. Check the first failing stage. Use 1024-byte packets as a single-variable comparison if packet loss or an MTU error is evident. There is no established universal 5000 kbps crash threshold. The client already requests H.264. Verify that codec in the log before changing the host's HEVC advertisement.

## Experiments

Use the default profile as the control for each row. Start with two minutes each and confirm the best combination with a 15-minute run. Only change one setting at a time.

| Test | Change | Watch |
|---|---|---|
| Newest completed texture | latest_frame = true | Compare decoded-to-present p95 with display evictions. Decoding still consumes references in order. |
| GamePad-only output | gamepad_only = true | TV goes black during play. Compare draw p95 and frame intervals. Menus still appear on both. |
| Input | input_poll_ms = 4, then 16 | Compare fresh reads per second, frame pacing and camera latency. Extra polls cannot force new hardware samples. |
| Audio | audio_samples = 512, then audio_queue_ms = 40 | Compare actual SDL period, trims, crackle and sync. The queue floor is two periods. To test stock buffering use 4096 and 0. |
| Compression | bitrate = 4000, 5000, 6000 | Compare peak frame bytes and decode time against FEC recoveries and network loss. |
| Socket size | video_buffer_kib = 1024 | Compare OS readback with default and watch burst losses. This is a capacity, not a deliberate playout delay. |
| SD overhead | logs = 1, then 0 | Keep the overlay unchanged. The last run produces no CSV files. |
| Overlay overhead | overlay = 0 | Keep detailed logs on. Compare draw time against baseline. |
| Color | color_range = full | Use a black/white clipping pattern. The shader is unchanged. Revert if highlights or shadows clip. |
| Vibration | rumble = true | GamePad player one only. Four strength bands, at most one second per command. Check that the motor stops on disconnect. |

A good first target for continuous motion is at least 59.5 completed draws per second in steady windows, no disconnects, decoder errors or telemetry loss, and less than 0.1% display evictions with latest-frame disabled. These are acceptance targets. Completed draws are not a physical LCD frame count. During diagnosis avoid interpreting the first or last partial window as steady state.

## Source findings and upstream review

The baseline fixed 92 KiB buffer dropped oversized units while returning success. T01 uses 512 KiB plus padding, checks each fragment and requests a fresh IDR on failure. The renderer uses three owned textures and a bounded queue of up to two ready frames. Selection happens after the prior flip wait. Textures are released after WHB finishes GPU work. An OS event replaces idle spinning. The dormant latest-frame option cuts the ready queue to one. The compressed queue remains separate so an occasional slow decode need not block UDP reception.

The input worker samples independently, sends changed states and periodically refreshes unchanged ones. It distinguishes missing fresh samples from controller removal. SDL plays native-endian Opus output and skips surplus decoded PCM instead of growing the queue indefinitely. Display behavior, decoder timing, audio output, vibration and SD reliability require real hardware.

| Upstream work | T01 decision |
|---|---|
| [#92 by wozt](https://github.com/GaryOderNichts/moonlight-wiiu/pull/92) | Implemented the behavior in a new parser. Multiword app titles, quotes, BOM, CRLF and missing final newline are supported. |
| [#65 by redcubie](https://github.com/GaryOderNichts/moonlight-wiiu/pull/65) | Implemented repeated addresses, plus a persisted one-based default index and L/R selection. |
| [#56 by jranderia3](https://github.com/GaryOderNichts/moonlight-wiiu/pull/56) | Adapted the range request to the current controls page and config. Full range remains optional. |
| [#82 by DGonzalezValls](https://github.com/GaryOderNichts/moonlight-wiiu/pull/82) | Deferred. The prototype polls the microphone without forwarding voice to the host. T01 never initializes it. |
| [#85](https://github.com/GaryOderNichts/moonlight-wiiu/pull/85) | Touchscreen emulation was already merged in the selected baseline. T01 exposes it alongside relative and absolute input. |
| [#30](https://github.com/GaryOderNichts/moonlight-wiiu/issues/30), [#53](https://github.com/GaryOderNichts/moonlight-wiiu/issues/53), [#60](https://github.com/GaryOderNichts/moonlight-wiiu/issues/60), [#84](https://github.com/GaryOderNichts/moonlight-wiiu/issues/84) | Added on-device editing, a disconnect chord, optional rumble and explicit reset on reconnect. Test repeated connections before calling #84 resolved. |

If queue delay climbs while assembly stays low, inspect decoder stalls before changing network settings. If decoding is steady but display intervals cluster near 33 ms, compare TV-off and newest-frame modes. If the traces are clean and the GamePad alone stutters, compare the console's TV output and the handheld radio link. A separate AX audio backend or revised H.264 output callback would require another build. They are not hidden options in T01.
