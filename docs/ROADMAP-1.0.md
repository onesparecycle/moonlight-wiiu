# Moonlight Ultimate · from RC1 to 1.0

## Goal and method

A wired Wii U should play a moving 854 × 480 H.264 SDR stream at 60 fps with dependable controls and sound. Use Sunshine as the reference. Compare Steam and emulator input separately. Keep the unmodified RC1 package and a backup of keys and settings. Each release has its own branch and WUHB. A successful host test permits a console trial. Only measured hardware results can qualify 1.0.

Each row starts with a failing test or an unverified physical observation. Implement the smallest change that passes, clean up without changing the observation, then rerun the previous suites. Collect the commit, WUHB SHA-256, OS and host version, numeric client logs, chosen knobs and result. Keep PINs, keys, host addresses and user game lists out of reports. Failures get a reproducible fixture before a fix. Preserve a safe fallback until the corresponding hardware check passes.

## Phase 1 · RC2 · trustworthy playback and recovery

| Red test | Green implementation | Regression or physical check |
|---|---|---|
| A synthetic run submits 60, 0 and 60 pictures in three seconds. Active-only FPS hides a stall. | Include empty middle windows. Report effective and active rates separately, slowest frames, gaps, timing distribution, loss and capture limits. | Expect 40 effective FPS, 60 in active windows and a gap near 1 s. Skip start-up idle time. Never interpret missing telemetry as a clean trace. |
| Execute returns success without a picture, or returns another buffer. | Track decoder output, validate ownership, dimensions and pitches. Retire only confirmed pictures. Request a reference refresh on unsafe output. | Mock empty, mismatched and correct callbacks. On Wii U verify 480p60 and 720p, cropped edges, black levels and matching output frame IDs before tuning. |
| A slow decode builds a compressed backlog. Dropping arbitrary reference pictures causes persistent corruption. | Opt in to bounded, rate-limited keyframe recovery. Keep newest-frame selection on the completed texture queue. | Compare steady input, a burst, sustained backlog and loss during recovery. Ensure recovery cannot request a keyframe on every frame. |
| Lose fresh VPAD reports while holding a direction or stylus. | Release stale input once, then re-arm on the first new report. | Verify no spurious release during faster-than-hardware polling. Unplug external controllers in different orders. |
| Pair to a stalled host, cancel, then reconnect. Drop the network while quit-on-exit is enabled. | Keep UI polling, interrupt pending operations, join before reuse and distinguish a local stop from host failure. | Test an old termination arriving at reconnect. Verify the game survives connection loss and cancel. |
| A malformed second address selects the first PC automatically. | Stop auto-launch on config recovery or validation warnings. | Test missing files, bad defaults, overwrites, backup restore and an explicitly selected host. |
| Slow SD writes or a long decode cause audio gaps. | Measure write delays, empty audio queues and input age. Isolate Steam audio work. Compare 1024/60 and 512/40 samples/ms. | Listen on headphones and speakers with audio peaks, rapid video and network interruption. Empty-queue counts are a proxy until backend underruns can be observed. |

Use the same 60-second moving sequence per change. Run the default, GamePad only, latest frame, 4 ms input and smaller audio periods separately. Compare the best combination against default with logging on and off. Revert any setting that increases stalls or audible gaps.

## Phase 2 · RC3 · console-first experience

| Red test | Green implementation | Regression or physical check |
|---|---|---|
| First run with only a stylus, then only buttons. Hold a tap, move away, lift and repeat. | Calibrated touch on each page, stable selection, address keyboard and explicit actions. Preserve button navigation. | Hit edges and dead space, save/discard, resume, long titles, missing apps, multiple controllers and translated glyphs at actual GamePad size. |
| Switch between Windows, M1, M5 and emulator profiles and reboot. | Per-host protocol, title and tuning, reusable presets, backward-compatible flat config. | No crossed hosts, identities or profiles. Preserve previous config on failed SD writes. |
| Artwork missing, corrupt, slow or oversized. | Bounded local artwork and a readable fallback. Keep navigation independent of image failure. | Test six visible entries, pagination, changing hosts, repeated entry and cache cleanup. |
| Open quick controls while moving, resume, disconnect or cancel a host quit. | Local in-game controls, neutral input while open and deliberate destructive actions. Keep stream and telemetry running. | Verify no menu keys leak to the game, no stuck motion, double quit or accidental exit. Test missing video while menu is open. |
| A second computer is asleep or unavailable. | Show the selected machine, connection state and recovery action. Add Wake-on-LAN for known MACs. | Verify unicast or broadcast on the same trusted LAN and a safe failure for unavailable MAC data. |

## Phase 3 · RC4 · interoperability and audio

1. **Steam pairing.** Test wrong code, timeout, cancellation, certificate rejection, offline host, revocation and power loss during save. Move the supported desktop PIN flow to an on-console worker only when a verified TLS store, clock and random source pass. Preserve the desktop helper. No PIN in logs. Check two PCs with different identities.
2. **Steam playback.** Replay valid session transitions and interrupted media. Accept a reference frame with previously validated parameter sets where appropriate. Recover from a resolution change by draining, renegotiating and reallocating. Test audio before video, repeated stalls, HID triggers, rumble duration and a locked desktop.
3. **Audio.** Compare SDL with an opt-in AX backend under identical traffic. Test 48 kHz stereo channel identity, endian conversion, drift, underruns, reconnect and system return. Keep SDL until the measured delay and dropout rate improve. Do not copy Toffee's ADPCM-specific workarounds.
4. **DSU.** Confirm pad zero, all corners, gyro axes and sign, drift, disconnect and receiver expiry on two actual emulators. Validate battery and charge reporting against the GamePad. Gate any return rumble on a documented receiver and negotiated support. Never enable an unauthenticated WAN listener.
5. **Compatibility.** Revisit outstanding [donor findings](donor-steam-relay.md) on the pinned sources. Keep host drivers, firmware fixes and emulator-specific keyboard defects in the host test matrix. Test microphone support only with a real end-to-end voice path and explicit opt-in.

## Phase 4 · RC5 · repeatability and tuning

- Feed known 60, 59.94 and 30 fps sequences, an idle desktop and injected bursts to a 60-second benchmark. Verify the inspector and an on-device results card agree within timing resolution. Separate warmup and cooldown. Include an SD-space estimate and export only numeric diagnostics.
- Repeat on Windows 10 and 11 with hardware H.264 and macOS M1 and M5 with VideoToolbox. Validate app switching, server display selection, audio routing and virtual input against the installed server version. Use a wired host and the official Wii U Ethernet adapter. Compare TV and GamePad side by side.
- Tune only after identifying the bottleneck. Compare adaptive polling, smaller copies and queue limits separately. Preserve all decoder references. Measure peak memory, SD write stalls, reconnect leaks and cold start. Disable features with unresolved regressions in the release preset.
- Add clean checkout builds, checksum and rollback checks on an independent machine. Re-run every host suite, the layout snapshots and the issue register check. Recheck all new or changed donor discussions before cutting the next candidate.

## Phase 5 · 1.0 · release decision

| Gate | Acceptance evidence |
|---|---|
| Motion | At least 59.5 effective completed draws/s during steady 60 fps content. Publish p50/p95/p99 intervals, worst freeze and counts of gaps over 33.3, 50 and 100 ms. Explain every sustained gap. |
| Endurance | Two hours per reference host without unexplained disconnects, persistent corruption, progressive audio drift or exhausted storage. Capture summary windows over the entire run. |
| Recovery | 20 successful reconnects, including induced host stops, link loss and returns to menu. No stuck controls, stray game quits, leaked sessions or deleted keys. |
| Latency | Film the physical press, host, TV and GamePad together at 240 fps or faster. Report sample count and median/p95. Under 50 ms median is a stretch goal. Client draw timestamps exclude the handheld radio and panel. |
| Usability | A new user pairs, chooses a game, saves, reconnects and exits with each supported input method. Verify accessible labels, long titles, readable feedback and error recovery. |
| Distribution | Match WUHB and RPX, test a fresh card and upgrade, include corresponding source and notices, sanitize examples, confirm no pairing data and document known limitations. |

Publish the actual matrix with failures and exclusions. Mark a protocol experimental if it lacks host or hardware evidence. Return to the last passing candidate when a mandatory gate fails. Do not promote solely on synthetic throughput or coverage percentages.
