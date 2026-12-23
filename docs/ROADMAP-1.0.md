# WarpU · from Moonlight Ultimate RC1 to 1.0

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

## RC3.2 · onboarding and identity

| First failing case | Implemented behavior | Still to verify |
|---|---|---|
| An empty SD setup requires an address. A late reply can change the highlighted computer. | A short Sunshine browse, explicit selection and stable DNS identity. The numeric endpoint is scoped to the session. | Test Ethernet with two PCs and multiple interfaces. Verify cancellation, DHCP and the absence of discovery while playing. |
| A renamed folder could discard pairing or combine two identities. | Validate the old identity as a set, stage the import and avoid replacing any existing destination. | On a spare card compare the old files before and after the first two launches, then test rollback. |
| A user cannot tell which release or contributors are behind the build. | Show the version, authorship, mission and credits on the console. Ship source and notices with the SD kit. | Inspect text, contrast, truncation and tap targets with the console font on TV and GamePad. |

## RC3.3 and RC3.4 · games and measurement

| First failing case | Implemented behavior | Still to verify |
| --- | --- | --- |
| Switching from Desktop to a Switch game can change input for the next desktop session. | Launch a selected Sunshine entry with a temporary DSU route. Check the subscription in Quick controls. | Run two games back to back with Lichii, then return to Desktop. Check touch, sticks and motion on the console. |
| A minute of motion with a frozen last second can still look like 60 FPS. | Bring the timed trial forward from Phase 4. A 3540-draw fixture reports 59.00 FPS. Compare the GamePad card, event trailer, Python inspector and offline viewer. | Perform the [same test](../server/trial.md) on hardware. Check both edges, camera timing, the SD write cost and repeated disconnects. |
| Optional motor queries inflate rejection counts. | Count well-formed probes separately. Leave motor output disabled. | Check input continuity with a probing emulator. See the [donor review](donor-rc34.md). |

## RC3.5 · recovery and controlled media experiments

| First failing case | Implemented behavior | Still to verify |
| --- | --- | --- |
| A blank host list leaves the player guessing. | Check local socket access, binding and IPv4 before automatic launch. Keep manual controls and context help available. | Reconnect the Ethernet cable, wait for a DHCP lease and repeat the check. Compare actual launch environments without assuming a launcher-specific fault. |
| Buttons work in menus but the game is silent. | Offer a local button and touch test, input route shortcuts and host-side tests. | Compare Direct, View only and DSU, disabled pad, missing or unlicensed driver, and incorrect player slot. |
| A first installation can overwrite a working host. | Offer pinned downloads, component checks, separate confirmation and a stopped-host configuration merge with a backup. | Verify native installer prompts, permissions, activation, rollback and old releases on the intended machines. |
| A slow display holds older decoded frames or audio accumulates. | Try age-gated surface replacement and opt-in AX stereo separately. Log each queue at the beginning and end of the run. | Measure actual offset with an external recording, compare under load and check stereo after repeated reconnects. |

## RC3.5.1 · one client, two launch paths

| First failing case | Host check | Required console evidence |
| --- | --- | --- |
| A graphics startup failure skips ProcUI shutdown. | Simulate early, HOME and system exits for the HBL channel, JP/US/EU Mii Maker and ordinary titles. Check re-entry and one relaunch. | Cold boot, disconnect, HOME and two reopens per available launcher. |
| A blocked socket sends an HBL user to Aroma. | Drive both return paths through the session loop and render the start and help screens. | Compare the last visible stage, address, manual IP and discovery on Ethernet. |
| A stale app or pairing key slips into a second ZIP. | Verify card format, release, byte-identical RPX, exact SD contents and source snapshot. | Test a clean card and an upgrade. Pair once and retain the same profile. |

Keep RC3.5 as the control. Use [the same 75-second trial](launchers.md#first-console-check) on RC3.5.1 before changing the audio backend or queue. Keep HBL experimental until its own tests pass. Collect a baseline from real hardware before advancing the release number to RC4.

## RC3.5.2 through RC3.9 · 23 December 2026

| Candidate | Regression first | Console acceptance still needed |
|---|---|---|
| RC3.5.2 | Reject invalid recovery data, never overwrite a profile from safe boot | Hold B, restore a known profile, relaunch via each loader |
| RC3.6 | Distinguish missing socket, failed SD access, missing video and missing audio | Exercise each real route, virtual controller and stereo channels |
| RC3.7 | Decline a changed computer or game ID. Keep pins across a first save | Wake a sleeping host, resume and return to Desktop |
| RC3.8 | Check draft cancellation, conflicting options, Cyrillic layout and touch | Read every page on the GamePad and TV, save and reboot |
| RC3.9 | Simulate three trials, interruption, authorization expiry and a slow consumer | Compare 480p60 on Ethernet with Live off, monitoring only and subscribed |

Use the [RC3.9 guide](rc39.md) and [physical trial procedure](qa.md). Host checks and the WebAssembly simulator cannot resolve this hardware gate.

## Phase 3 · RC4 · interoperability and audio

1. **Steam pairing.** Test wrong code, timeout, cancellation, certificate rejection, offline host, revocation and power loss during save. Move the supported desktop PIN flow to an on-console worker only when a verified TLS store, clock and random source pass. Preserve the desktop helper. No PIN in logs. Check two PCs with different identities.
2. **Steam playback.** Replay valid session transitions and interrupted media. Accept a reference frame with previously validated parameter sets where appropriate. Recover from a resolution change by draining, renegotiating and reallocating. Test audio before video, repeated stalls, HID triggers, rumble duration and a locked desktop.
3. **Audio.** Compare SDL with an opt-in AX backend under identical traffic. Test 48 kHz stereo channel identity, endian conversion, drift, underruns, reconnect and system return. Keep SDL until the measured delay and dropout rate improve. Do not copy Toffee's ADPCM-specific workarounds.
4. **DSU.** Confirm pad zero, all corners, gyro axes and sign, drift, disconnect and receiver expiry on two actual emulators. Validate battery and charge reporting against the GamePad. Gate any return rumble on a documented receiver and negotiated support. Never enable an unauthenticated WAN listener.
5. **Compatibility.** Revisit outstanding donor findings in `docs/donor-register.md` on the pinned sources. Keep host drivers, firmware fixes and emulator-specific keyboard defects in the host test matrix. Test microphone support only with a real end-to-end voice path and explicit opt-in.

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

## Progress on 22 December 2026

RC2 and RC3 are built candidates for console testing. The test gates below distinguish the code exercised by host tests from the remaining physical observations. RC4, RC5 and 1.0 are plans. No measured GamePad latency or hardware frame rate is available yet.

| Phase | Test evidence | Next decision |
|---|---|---|
| RC2 | `tests/media` exercises 400,000 ownership transitions, missing or delayed output and a burst of old P frames. `tests/jobs` cancels a real loopback HTTP request and permits one short rollback. `tests/telemetry` counts a zero-output second. The Steam lifecycle fixture holds video while audio drains. | On Wii U verify the actual Y/UV layout and callback timing. One delayed frame is supported. A second missing output or unexpected destination requests resynchronization. If startup repeats, capture numeric events and compare RC1 before tuning bitrate. |
| RC3 | `tests/config`, `tests/menu`, `tests/session`, `tests/wake` and `tests/quick` cover profile selection, tap edges, six-card paging, PNG errors, wake packets, neutral input routes, local audio gain and explicit quit. | Verify real stylus, calibration, HDMI, SD speed, external pads and LAN wake. Check that a quick panel opens during video loss and that application selection survives reboot. |
| RC4 | Start with captured, consented, sanitized device observations and turn each unexpected result into a failing fixture. | Prioritize demonstrable failures before optional microphone, TV-only mode, custom host port or standalone controller work. Keep platform drivers, remote firmware, host desktop management and Toffee-specific transport outside the client. |
| RC5 | Replay one fixture per failure against the latest candidate and the last working package. Record both distributions, sample sizes and negative results. | Promote a tuning change only after paired runs improve latency without losing stability. Keep a baseline preset on every candidate. |
| 1.0 | Check every gate in Phase 5, publish a per-host matrix and record failures. | Ship a narrow, verified Sunshine core if it qualifies. Leave unqualified features experimental. Hold release if any core gate is red. |

### TV and GamePad test sequence

Use a frame counter and test chart with thin borders, four distinct corners, a moving vertical line and grayscale steps. Use a known stereo click aligned to a visible flash. Begin with the TV in game mode. Record HDMI output selection, source refresh, encoded dimensions and the panel being observed separately.

| Phase | Failing observation to reproduce | Change and passing test |
|---|---|---|
| RC2 | A moving line skips on both screens or one output crops a border. | Compare 854 × 480 at 60 fps with both displays and with GamePad only. Require all four markers and correct range. Correlate queue, decode, GX2 wait, SD and audio events. GamePad-only must clear the TV during play and restore the menu on exit. |
| RC3 | The overlay obscures actions, a quick menu flashes between video frames or touch misses on one page. | Repeat Home, keyboard, app grid, settings, resume, panel and quit confirmation at actual display size. No menu flashes on ordinary 16.7 ms gaps. Test 720p60 with the tv-quality preset as a separate experiment. It requests a 1280 × 720 stream and still draws to both screens. |
| RC4 | A source switches sizes midstream or audio drifts after an external display change. | Reject or safely renegotiate the new geometry. Repeat ten changes without stale buffers or stretched chroma. Compare HDMI audio with the handheld speaker and headphones. Record click-to-flash offset at start and end. |
| RC5 | A 59.94 Hz source slowly loses cadence against a 60 Hz target. | Compare 30, 59.94 and 60 Hz sources over the same sequence. Record repeat/drop patterns, raw counts and p95/p99 intervals. Compare the host, TV and GamePad in a single camera view. Treat local draw timing and visible light as separate measurements. |
| 1.0 | A mode passes short runs but fails after repeated reconnects. | Apply motion, endurance, recovery and latency gates to every advertised mode. Publish a separate supported or experimental status for 480p dual display, GamePad-only and 720p dual display. |

### Release procedure and rollback

1. In the checkout run `bash tests/rc.sh`, `python3 tools/check_donors.py`, `make clean && make -j4 dist` and `python3 tools/verify_wuhb.py warpu.wuhb --rpx warpu.rpx`. Repeat the build from a clean archive. Verify the WUHB against the SHA256SUMS file for that branch.
2. Back up the entire SD app directory. Compare both candidates with a flat file before switching to RC3 named sections. Preserve the flat backup and matching pairing files for a rollback. Never copy a sectioned file to an older client. Exit before removing the card.
3. On the official wired Wii U adapter, start with H.264 SDR, stereo, 854 × 480 at 60 fps, 3500 kbps, 1392 bytes. Keep logs and overlay at 2 for diagnosis. Run 75 seconds with motion. Read the fixed trial separately from the trailing diagnostics using `python3 tools/inspect_logs.py PATH --seconds 60 --html report.html`. Whole summary windows may extend the requested interval. Check final zero-output windows and the stop event separately.
4. Keep a row for each repetition with build digest, platform, capture source, encoder, preset, duration, effective FPS, p95/p99 interval, worst gap, decode time, queue age, draw time, empty-audio observations, lost telemetry, visible faults and result. Treat missing evidence as unverified. Restore the last working package and config if output goes black or keys fail to load.
5. The offline tracker snapshot in `docs/donor-register.md` covers 91 Moonlight Wii U items, 203 Lichii items and one Steam Link item. It maps 161 issues and 134 PRs to review notes and actions. Moonlight #61 and one comment each on #60 and #64 were unavailable. Re-query all three indexes including closed and merged entries, compare update timestamps, review changed discussions and adjust the snapshot and tests before each candidate.
