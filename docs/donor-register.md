# Donor review register

Snapshot refreshed 22 December 2026. This register maps every indexed public item to the earlier review note and its RC disposition or test plan. It stores only item numbers, type, state, update date and concise review actions; it does not reproduce tracker bodies, comments, logs or personal identifiers.

| Code | Item | Type | Indexed state | Updated | Previous review mapping and RC action |
|---|---:|---|---|---|---|
| LW | #1 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Donor CI maintenance. Build and verify the RC1 WUHB and RPX with this repository's toolchain and workflow. |
| LW | #2 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Donor CI maintenance. Verify that the RC1 package can be retrieved and unpacked with its example configuration. |
| LW | #3 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Donor documentation tooling. Validate RC1 Markdown and links with this repository's tools. |
| LW | #4 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use Sunshine reachability, pairing, the selected route and DSU telemetry to diagnose RC1 setup. |
| LW | #5 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use this repository's release checks for build, tests and packaging. |
| LW | #6 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Apollo administration stays host-side. Test that DSU-only suppresses Moonlight mouse, touch and controller input. |
| LW | #7 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Test the RC1 WUHB in Aroma against Sunshine at 854 × 480 and 60 FPS using a conservative starting bitrate. |
| LW | #8 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use a real Wii U and a wired baseline to check all four and log the actual stream settings. |
| LW | #9 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use the checked-in RC1 build and package workflow. Inspect both formats and smoke-test the WUHB from the Aroma menu. |
| LW | #10 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — RC1 has separate wire and UDP tests. Verify Lichii discovers pad 0 at the Wii U LAN address on port 26760 and receives buttons and sticks. |
| LW | #11 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Keep motion opt-in. Test all six stationary and moving axes, signs, scale and drift on Wii U hardware. |
| LW | #12 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use RC1 bounds X 0–853 and Y 0–479. Test all four corners, center, release and held drags in an undocked game. |
| LW | #13 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — RC1 uses mutually exclusive routes. Confirm zero advertised Moonlight controllers and no host mouse movement with DSU enabled. |
| LW | #14 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — For RC1 use the Wii U LAN IPv4 address and the RC1 touch bounds. Verify the emulator retains those overrides. |
| LW | #15 | issue | closed | 2026-12-05 | [lichii-001-100.md](lichii-001-100.md) — For Sunshine test the configured capture endpoint with simultaneous game and desktop audio and record what the host retains. |
| LW | #16 | issue | closed | 2026-12-10 | [lichii-001-100.md](lichii-001-100.md) — If testing an isolated Sunshine setup, check typing, mouse movement, desktop audio and Show Desktop during play. |
| LW | #17 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Keep RC1 on explicit Sunshine app entries. Test app selection and selection persistence across reconnects. |
| LW | #18 | issue | closed | 2026-12-19 | [lichii-001-100.md](lichii-001-100.md) — Use the RC1 SD-card install instructions. Check coexistence with T01 and an upgrade using existing Sunshine pairing keys. |
| LW | #19 | issue | open | 2026-12-22 | [lichii-001-100.md](lichii-001-100.md) — Check RC1's tuning menu and local button chords. Verify brightness adjustments or exit gestures do not cause unexpected host input. |
| LW | #20 | issue | closed | 2026-11-28 | [lichii-001-100.md](lichii-001-100.md) — Test face buttons, shoulders, Plus, Minus and HOME. Check local exit separately and leave TV behavior subject to hardware evidence. |
| LW | #21 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use the wired Wii U configuration as the first RC1 baseline. External bridge adapters are outside the client build. |
| LW | #22 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Keep ordinary console-to-GamePad pairing for Wii U and run the separate Sunshine PIN pairing smoke test. |
| LW | #23 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Direct radio pairing does not transfer to RC1. Verify Sunshine's displayed PIN and retained pairing through a client restart. |
| LW | #24 | issue | open | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Keep the audit as provenance for RC1 and retain the independent protocol and route test evidence for any future proposal. |
| LW | #25 | issue | closed | 2026-12-10 | [lichii-001-100.md](lichii-001-100.md) — Document the RC1-specific bounds and build 457 touch floor. Verify a game receives actual touchscreen interaction. |
| LW | #26 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Apollo config editing stays host-side. RC1 verification covers its own config reload, route persistence and packaging. |
| LW | #27 | issue | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Keep the RC1 input option names and defaults consistent across the config parser, menu and example. |
| LW | #28 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Project governance item. Use RC1's own contribution and attribution conventions. |
| LW | #29 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use the donor's DSU observations as reference for RC1. Direct-mode performance measures a different transport. |
| LW | #30 | issue | closed | 2026-12-10 | [lichii-001-100.md](lichii-001-100.md) — Test RC1 suspend, reconnect and input recovery on the console. The donor result covers its own direct bridge. |
| LW | #31 | issue | closed | 2026-12-10 | [lichii-001-100.md](lichii-001-100.md) — Use separate native-stream, DSU-input and physical gyro checks on Wii U. Exercise stick centering and full travel in a game. |
| LW | #32 | issue | closed | 2026-12-05 | [lichii-001-100.md](lichii-001-100.md) — Direct radio hardware and Barista remain outside Wii U RC1. |
| LW | #33 | issue | closed | 2026-12-05 | [lichii-001-100.md](lichii-001-100.md) — Use Sunshine on the host and the Wii U as the RC1 endpoint. Keep host and client requirements explicit in setup. |
| LW | #34 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Donor maintenance automation. No Wii U runtime action. |
| LW | #35 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Test RC1's Wii U address and touch bounds in a separate emulator profile with pad 0 selected. |
| LW | #36 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Treat capture isolation as a host test. Check both the stream output and the Windows default endpoint before and after the session. |
| LW | #37 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — With a custom Sunshine endpoint, check host capture selection and recovery when the endpoint becomes unavailable. |
| LW | #38 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Use distinct game and desktop sounds to verify actual routing. Check the endpoint meter if the application mixer is ambiguous. |
| LW | #39 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — If RC1 plays unexpected audio or silence, verify the launched Lichii profile and per-game endpoint before diagnosing Wii U decode. |
| LW | #40 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — Host-side refactor. Use RC1's configuration tests for its own parser and effective values. |
| LW | #41 | PR | closed | 2026-11-25 | [lichii-001-100.md](lichii-001-100.md) — For RC1, use named Sunshine apps and check that reconnect resumes the selected app correctly. |
| LW | #42 | PR | closed | 2026-11-26 | [lichii-001-100.md](lichii-001-100.md) — A muted capture can originate on the host. Compare game volume and endpoint output before changing Wii U audio handling. |
| LW | #43 | issue | closed | 2026-11-26 | [lichii-001-100.md](lichii-001-100.md) — Windows driver research stays outside the WUHB. Check whether ordinary Sunshine audio is working before testing custom endpoints. |
| LW | #44 | issue | closed | 2026-11-26 | [lichii-001-100.md](lichii-001-100.md) — An endpoint-level check can isolate a Sunshine routing problem from an RC1 audio-output problem. |
| LW | #45 | issue | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Treat independently installed endpoint behavior as a host variable. Run an audible–silent–audible playback check if using that endpoint. |
| LW | #46 | issue | closed | 2026-12-09 | [lichii-001-100.md](lichii-001-100.md) — Keep RC1 packaging independent of donor driver redistribution. |
| LW | #47 | issue | closed | 2026-12-14 | [lichii-001-100.md](lichii-001-100.md) — Keep endpoint management with the host. Verify an optional custom endpoint still routes after reconnect or reboot. |
| LW | #48 | PR | closed | 2026-11-26 | [lichii-001-100.md](lichii-001-100.md) — Use the standalone Wii U package without bundling Windows audio drivers. |
| LW | #49 | PR | closed | 2026-11-26 | [lichii-001-100.md](lichii-001-100.md) — For host troubleshooting, compare an endpoint capture with RC1 playback and session counters. |
| LW | #50 | PR | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Test sustained silence followed by resumed audio if evaluating a host capture endpoint with similar behavior. |
| LW | #51 | PR | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Donor README maintenance. Preserve RC1's own project identification and notices in distribution. |
| LW | #52 | issue | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Verify player 1 is assigned to UDP pad 0 and respond to physical inputs before testing in-game behavior. |
| LW | #53 | issue | closed | 2026-11-28 | [lichii-001-100.md](lichii-001-100.md) — Exercise HOME in DSU-only and regular Moonlight routes on a Windows host. Distinguish an emulator action from the Windows overlay. |
| LW | #54 | PR | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Use a distinct emulator input profile and check all physical controls end to end using the RC1 pad. |
| LW | #55 | issue | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — For parallel local play, launch a separate emulator profile through the Sunshine app and verify its intended save and controller behavior. |
| LW | #56 | PR | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Treat the launch arguments and config as Sunshine host setup. Verify which emulator profile the selected app uses. |
| LW | #57 | issue | closed | 2026-11-29 | [lichii-001-100.md](lichii-001-100.md) — Check host profile isolation and microphone defaults if the streamed emulator offers microphone input. |
| LW | #58 | issue | closed | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — An existing Sunshine app entry may still launch the desktop emulator profile. Verify the actual executable and arguments. |
| LW | #59 | issue | open | 2026-12-15 | [lichii-001-100.md](lichii-001-100.md) — Treat a reproducible Lichii keyboard hang as a host-emulator issue. Test gyro separately and avoid promising a firmware-keyboard fix. |
| LW | #60 | issue | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Use wire tests and the emulator preview for diagnosis, then test each input class in an actual game. |
| LW | #61 | PR | closed | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Use RC1's wire, pad and UDP tests for local coverage and an emulator session for end-to-end verification. |
| LW | #62 | issue | closed | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Require build 457 or later for Lichii touch and test a handheld game with DSU as the first server and pad 0 selected. |
| LW | #63 | PR | merged | 2026-11-27 | [lichii-001-100.md](lichii-001-100.md) — Differentiate calibration from game delivery in RC1 troubleshooting. Check the emulator build before changing coordinate settings. |
| LW | #64 | PR | merged | 2026-11-28 | [lichii-001-100.md](lichii-001-100.md) — Check each corresponding bit in RC1, including shoulders and trigger analog fields. Use RC1's native touch scale. |
| LW | #65 | PR | merged | 2026-11-28 | [lichii-001-100.md](lichii-001-100.md) — Ordinarily test RC1 with an installed Lichii release containing the fix. Record the exact build in hardware results. |
| LW | #66 | PR | merged | 2026-11-28 | [lichii-001-100.md](lichii-001-100.md) — Confirm that DSU mode adds no Moonlight virtual controller and leaves the Windows desktop usable during HOME checks. |
| LW | #67 | PR | merged | 2026-11-28 | [lichii-001-100.md](lichii-001-100.md) — Limit RC1 GamePad forwarding claims to implemented controls, touch and experimental motion. Host microphone privacy belongs to the emulator profile. |
| LW | #68 | issue | closed | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Test deliberate stream exit and cable loss while holding input. Check the clean-exit release separately from the receiver timeout after hard loss. |
| LW | #69 | PR | merged | 2026-11-29 | [lichii-001-100.md](lichii-001-100.md) — Use an explicitly separate emulator test profile and verify ordinary host controller and audio settings after the stream ends. |
| LW | #70 | PR | merged | 2026-11-29 | [lichii-001-100.md](lichii-001-100.md) — Keep the RC1 quick start specific to Aroma, Sunshine pairing and optional DSU. |
| LW | #71 | PR | merged | 2026-11-29 | [lichii-001-100.md](lichii-001-100.md) — Describe DSU motion and Steam as experimental and report Wii U hardware verification separately. |
| LW | #72 | PR | merged | 2026-11-29 | [lichii-001-100.md](lichii-001-100.md) — Use a numeric LAN IPv4 address for DSU setup and diagnose native controller dependencies by route. |
| LW | #73 | PR | merged | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — Retain a face-button regression with Nintendo positions and validate Sunshine audio routing separately from DSU. |
| LW | #74 | issue | closed | 2026-12-09 | [lichii-001-100.md](lichii-001-100.md) — Check neutral, low deflection and full range. Apply any additional deadzone through the emulator profile. |
| LW | #75 | issue | closed | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — Test both RC1 sticks after release and at full range. Avoid stacking additional deadzones on raw DSU values. |
| LW | #76 | PR | merged | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — Verify RC1 supplies neutral and axis endpoints. Calibrate in the emulator if needed. |
| LW | #77 | PR | merged | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — For a Lichii-specific Sunshine entry, confirm old shortcuts still run the intended emulator profile. |
| LW | #78 | issue | closed | 2026-12-05 | [lichii-001-100.md](lichii-001-100.md) — Use ordinary Sunshine capture for the first RC1 test. Evaluate dedicated-monitor isolation separately. |
| LW | #79 | issue | closed | 2026-12-09 | [lichii-001-100.md](lichii-001-100.md) — If testing an isolated Sunshine display, verify the emulator launches on the captured display after monitor topology changes. |
| LW | #80 | PR | merged | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — Hold a stick, button and touch during loss and reconnect. Verify the installed Lichii release reaches neutral. |
| LW | #81 | PR | merged | 2026-11-30 | [lichii-001-100.md](lichii-001-100.md) — Test RC1 reconnect and app resume through normal client controls. Host power automation is outside this package. |
| LW | #82 | issue | closed | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Use RC1's session tests for start, stop and reconnect. No Windows watcher needed for the wired baseline. |
| LW | #83 | issue | open | 2026-12-22 | [lichii-001-100.md](lichii-001-100.md) — On Wii U, deliberately cycle the GamePad or console connection and check that a new RC1 session starts cleanly. New comment review: Toffee fork hardware checks confirmed DSU battery/charge and power/headphone/volume; test rumble after the sender change. Preserve Wii U battery mapping for RC4 pending independent validation. |
| LW | #84 | PR | merged | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Use RC1's native pad tests and a live emulator readout to distinguish local axis sampling from host calibration. |
| LW | #85 | issue | closed | 2026-12-10 | [lichii-001-100.md](lichii-001-100.md) — Verify RC1 exits and restarts cleanly after Sunshine restart or network interruption using the intended display on the host. |
| LW | #86 | PR | merged | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — RC1 lifecycle testing should cover rapid stop/start and neutral input across successive sessions. |
| LW | #87 | PR | merged | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Preserve a dedicated Wii U exit chord and treat TV-button availability as a physical check. |
| LW | #88 | PR | merged | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Use a release with the DSU timeout fix and verify forced interruption clears input. |
| LW | #89 | PR | merged | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Donor maintenance tooling. No RC1 build or runtime action. |
| LW | #90 | PR | merged | 2026-12-01 | [lichii-001-100.md](lichii-001-100.md) — Donor utility regression. RC1 packaging does not use this command. |
| LW | #91 | PR | merged | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Donor workflow change. No RC1 runtime action. |
| LW | #92 | PR | merged | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Test RC1 as first server, pad 0, with correct touch bounds, including corners and release in handheld mode. |
| LW | #93 | PR | merged | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Prefer observable state transitions with a bounded timeout in any RC1 reconnect regression. |
| LW | #94 | PR | merged | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Use the same progression for the Wii U run, recording versions, stream settings and head-to-head TV/GamePad behavior. |
| LW | #95 | issue | closed | 2026-12-03 | [lichii-001-100.md](lichii-001-100.md) — RC1 selects a configured Sunshine app and has no need to inspect game containers. |
| LW | #96 | PR | merged | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Game-library classification stays with the host. |
| LW | #97 | PR | merged | 2026-12-02 | [lichii-001-100.md](lichii-001-100.md) — Verify the RC1 archive contains its declared Wii U executable, configuration and notices. Donor distribution policy applies to its own release. |
| LW | #98 | issue | closed | 2026-12-05 | [lichii-001-100.md](lichii-001-100.md) — Use wired Wii U as the LAN baseline. The console-to-GamePad radio remains a separate variable when comparing TV and GamePad stutter. |
| LW | #99 | PR | merged | 2026-12-03 | [lichii-001-100.md](lichii-001-100.md) — When RC1 stutter affects only the GamePad, compare TV output before changing Sunshine or LAN settings. |
| LW | #100 | PR | merged | 2026-12-03 | [lichii-001-100.md](lichii-001-100.md) — Keep RC1 independent of emulator files and game metadata. Select titles through the Sunshine host. |
| LW | #101 | issue | closed | 2026-12-03 | [lichii-101-200.md](lichii-101-200.md) — Out of scope for a streaming client. Sunshine owns app discovery. |
| LW | #102 | PR | merged | 2026-12-03 | [lichii-101-200.md](lichii-101-200.md) — Keep the host's app list as the integration boundary. |
| LW | #103 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Use the test order as a reference and collect Wii U TV and GamePad results separately. |
| LW | #104 | issue | closed | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Treat the board's latency and range as Toffee-only measurements. Measure the console path on its own hardware. |
| LW | #105 | issue | closed | 2026-12-04 | [lichii-101-200.md](lichii-101-200.md) — Use an undocked handheld DSU profile and compare a game that supports touch with one that supports physical controls. |
| LW | #106 | issue | open | 2026-12-21 | [lichii-101-200.md](lichii-101-200.md) — Keep native VPAD motion opt-in. Test static gravity and independent rotations in Lichii and Cemu. |
| LW | #107 | PR | merged | 2026-12-04 | [lichii-101-200.md](lichii-101-200.md) — Document the receiver-side setup and verify existing mappings survive a profile update. |
| LW | #108 | PR | merged | 2026-12-04 | [lichii-101-200.md](lichii-101-200.md) — Repeat the input checks with a separate RC1 DSU profile. |
| LW | #109 | PR | merged | 2026-12-04 | [lichii-101-200.md](lichii-101-200.md) — Verify axes in-game before treating successful DSU enumeration as motion support. |
| LW | #110 | issue | open | 2026-12-21 | [lichii-101-200.md](lichii-101-200.md) — Use clean and impaired Sunshine control runs to distinguish local radio or packet loss from encoder and decoder errors. |
| LW | #111 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Exercise failed initial Sunshine connections and subsequent retries. |
| LW | #112 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Measure RC1 retries after brief and extended interruptions before tuning timeouts. |
| LW | #113 | issue | closed | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Use isolated addresses, ports and state for DSU tests. |
| LW | #114 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Leave capture and audio routing with Sunshine. Record the selected endpoints for isolation tests. |
| LW | #115 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Verify comparable observables on RC1 and measure its own startup delay. |
| LW | #116 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Use separate DSU fixtures when testing alongside a live console session. |
| LW | #117 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Keep RC1's test detail accessible in CI logs and preserve its media and input checks. |
| LW | #118 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — With DSU selected, verify an emulator receives input while the host mouse and ordinary controller stay idle. |
| LW | #119 | issue | closed | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Keep the RC1 Opus/SDL path and check audio continuity and sync during active gameplay. |
| LW | #120 | issue | closed | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Virtual display arrangement belongs to the host. Include a multi-display Sunshine smoke test when testing capture isolation. |
| LW | #121 | issue | open | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Test camera stick range separately from motion and confirm gyro with a motion-aware game. |
| LW | #122 | issue | closed | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Use Sunshine's advertised app list and test launch and resume from a populated host. |
| LW | #123 | issue | closed | 2026-12-11 | [lichii-101-200.md](lichii-101-200.md) — Keep native Sunshine as the default host path. |
| LW | #124 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Treat it as a different transport. Reuse receiver-side test cases for the Wii U path. |
| LW | #125 | PR | open | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Defer board compatibility. Borrow the known-good baseline and one-change-at-a-time test design. |
| LW | #126 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Capture separate evidence for video, audio and controller transport in RC1. |
| LW | #127 | PR | merged | 2026-12-05 | [lichii-101-200.md](lichii-101-200.md) — Report console hardware verification independently of donor readiness. |
| LW | #128 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Compare the Wii U menu, a simple diagnostic tone and busy game audio on the same hardware. |
| LW | #129 | issue | closed | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Use sustained in-game audio as the stress case and compare underruns with frame timing. |
| LW | #130 | PR | merged | 2026-12-08 | [lichii-101-200.md](lichii-101-200.md) — Use the measurement method with console VPAD values. Verify angular units, 90° turns and neutral bias. |
| LW | #131 | issue | closed | 2026-12-08 | [lichii-101-200.md](lichii-101-200.md) — Test each stick's natural return to center with motion off before evaluating gyro drift. |
| LW | #132 | PR | merged | 2026-12-08 | [lichii-101-200.md](lichii-101-200.md) — Keep RC1's raw DSU stick contract and use receiver calibration when hardware tests show drift. |
| LW | #133 | PR | merged | 2026-12-08 | [lichii-101-200.md](lichii-101-200.md) — Check both releases from every direction and preservation of endpoints. |
| LW | #134 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Correlate RC1 queue counters with audible glitches under moving load. The measured codec artifacts are donor-specific. |
| LW | #135 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — RC1 requires no Windows virtual audio driver. |
| LW | #136 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Use RC1's own package manifest and keep optional host drivers external. |
| LW | #137 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — The console DSU mapper already leaves deadzones to the receiver. Record the receiver build in hardware reports. |
| LW | #138 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Exercise the native Sunshine app list, including names with punctuation. |
| LW | #139 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Record the actual capture target when testing Sunshine on multiple displays. |
| LW | #140 | PR | merged | 2026-12-09 | [lichii-101-200.md](lichii-101-200.md) — Use Sunshine's display selection and verify game and capture placement with two or more monitors. |
| LW | #141 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Test right-stick camera movement with all four directions and both diagonals. |
| LW | #142 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Optional host-side capture test. Verify actual post-change position if using a virtual display. |
| LW | #143 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Check Win+D during optional separate-display capture and describe any host behavior observed. |
| LW | #144 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Keep RC1 dependencies and hardware status tied to its own interfaces and tests. |
| LW | #145 | issue | open | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Outside the Wii U console hardware target. |
| LW | #146 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Track motion validation separately from base input and session acceptance. |
| LW | #147 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Test bare HOME, Plus and Minus against the RC1 disconnect shortcuts. Backlight behavior here belongs to the bridge. |
| LW | #148 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Publish RC1's console-specific prerequisites and tested limitations. |
| LW | #149 | PR | merged | 2026-12-10 | [lichii-101-200.md](lichii-101-200.md) — Verify center, edges, corners and release using RC1's receiver bounds of 0–853 and 0–479. |
| LW | #150 | issue | closed | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Run a fresh SD install and an upgrade from the prior build, including app selection and reconnect. |
| LW | #151 | issue | closed | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Record the Wii U build, OS environment, host software and test matrix for each RC1 run. |
| LW | #152 | issue | closed | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Verify the exact WUHB and config bundle, and distinguish integrity checks from executable signing. |
| LW | #153 | issue | closed | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Validate the Wii U quick start from fresh media and include the steps for finding per-session logs. |
| LW | #154 | issue | closed | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Keep the existing RC1 distribution workflow. A mirror is outside this review. |
| LW | #155 | issue | closed | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Keep emulator keyboard work separate and verify any Sunshine text input through its own input route. |
| LW | #156 | PR | merged | 2026-12-11 | [lichii-101-200.md](lichii-101-200.md) — Gate RC1 on its own audio and input paths. |
| LW | #157 | PR | merged | 2026-12-11 | [lichii-101-200.md](lichii-101-200.md) — Avoid imposing Apollo-specific setup on native Sunshine users. |
| LW | #158 | PR | merged | 2026-12-11 | [lichii-101-200.md](lichii-101-200.md) — Keep third-party Windows driver downloads outside RC1 setup. |
| LW | #159 | PR | merged | 2026-12-11 | [lichii-101-200.md](lichii-101-200.md) — If testing dedicated Sunshine audio, record defaults before and after the host-side routing change. |
| LW | #160 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Include host endpoint changes in optional capture-isolation tests and check for fallback to the default device. |
| LW | #161 | issue | open | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Test a console reconnect after normal shutdown. Serial-port sharing and direct bridge pairing are outside RC1. |
| LW | #162 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Borrow the before/after timing method for console sessions. |
| LW | #163 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — When diagnosing wrong audio, compare the effective Sunshine endpoint before and after unplug or driver restart. |
| LW | #164 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — RC1's guide should reflect its independent audio path and observed test results. |
| LW | #165 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Keep the observed host and console versions with hardware results. |
| LW | #166 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Verify artifact version, embedded metadata and release checksums before publishing RC1. |
| LW | #167 | PR | merged | 2026-12-14 | [lichii-101-200.md](lichii-101-200.md) — Include exact startup and log retrieval steps in the Wii U tester instructions. |
| LW | #168 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — No change to the RC1 release destination. |
| LW | #169 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Separate tested DSU receiver versions from minimum known compatibility. |
| LW | #170 | issue | closed | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — No Windows task is required by RC1. Use clean profiles for optional host integration tests. |
| LW | #171 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Keep unrelated user config intact when checking cleanup or upgrades. |
| LW | #172 | issue | closed | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Test app discovery and selection with punctuation, whitespace and stale entries. |
| LW | #173 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Prefer exact host app titles in the Wii U list and validate multiword and punctuated names. |
| LW | #174 | issue | open | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Record RC1's actual signing and checksum state independently. |
| LW | #175 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Keep release provenance tied to artifacts emitted by RC1's own workflow. |
| LW | #176 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Synchronize RC1 documentation with the exact packaged version and hardware status. |
| LW | #177 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — Use measured transport behavior to set RC1 reconnect expectations. |
| LW | #178 | issue | closed | 2026-12-16 | [lichii-101-200.md](lichii-101-200.md) — Include repeated fullscreen app launches when troubleshooting host capture geometry. |
| LW | #179 | issue | open | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Keep emulator defects separate from RC1 touch transport and compare keyboard and stylus behavior at the receiver. |
| LW | #180 | PR | merged | 2026-12-15 | [lichii-101-200.md](lichii-101-200.md) — No emulator keyboard change. Test Sunshine desktop keyboard interaction independently if relevant. |
| LW | #181 | PR | merged | 2026-12-16 | [lichii-101-200.md](lichii-101-200.md) — Host-only window management. Capture repeated app transitions in an optional multi-display test. |
| LW | #182 | PR | merged | 2026-12-19 | [lichii-101-200.md](lichii-101-200.md) — Use Aroma's normal SD-card launch path, with explicit fresh-install and upgrade checks. |
| LW | #183 | PR | merged | 2026-12-16 | [lichii-101-200.md](lichii-101-200.md) — Compare TV and GamePad symptoms on the console and use a strong-link control before blaming radio. |
| LW | #184 | PR | merged | 2026-12-19 | [lichii-101-200.md](lichii-101-200.md) — No change to console wireless configuration. |
| LW | #185 | issue | open | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Treat C5-Zero antenna selection as bridge-specific. Keep console reconnect testing independent. |
| LW | #186 | PR | merged | 2026-12-19 | [lichii-101-200.md](lichii-101-200.md) — Record RC1 file names and test upgrades from the previous Wii U build. |
| LW | #187 | PR | merged | 2026-12-20 | [lichii-101-200.md](lichii-101-200.md) — Ensure RC1 documentation points to the correct Wii U artifact. |
| LW | #188 | PR | merged | 2026-12-20 | [lichii-101-200.md](lichii-101-200.md) — Use RC1 FEC, assembly and IDR telemetry to distinguish packet loss from persistent visual artifacts. |
| LW | #189 | issue | open | 2026-12-21 | [lichii-101-200.md](lichii-101-200.md) — Fault-test RC1's own IDR path across a rejected or incomplete frame and confirm recovery. |
| LW | #190 | issue | closed | 2026-12-21 | [lichii-101-200.md](lichii-101-200.md) — Include long, low-motion scenes and losses under a separate control when validating RC1 video. |
| LW | #191 | PR | merged | 2026-12-21 | [lichii-101-200.md](lichii-101-200.md) — Sunshine uses regular H.264. Keep reference continuity checks and repeat any persistent corruption on the TV output. |
| LW | #192 | PR | closed | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Use completed hardware results as evidence and treat proposed checks as pending. |
| LW | #193 | PR | merged | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — If a tester also owns a direct bridge, power it down for the unambiguous Wii U pairing control. |
| LW | #194 | issue | closed | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Test ordinary RC1 reconnect against an unavailable and then restored host. |
| LW | #195 | PR | merged | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Measure RC1 session recovery independently of bridge process restarts. |
| LW | #196 | PR | open | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Bridge-only prototype. Exercise RC1's existing cancel and reconnect cleanup. |
| LW | #197 | PR | open | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Bridge-only prototype. Keep RC1 transport behavior tied to its own session state. |
| LW | #198 | PR | merged | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Check Opus/SDL audio order and gaps while stressing video, and watch queue age and A/V sync. |
| LW | #199 | PR | merged | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Outside native Wii U streaming. Use the console hardware test plan for wireless comparisons. |
| LW | #200 | PR | merged | 2026-12-22 | [lichii-101-200.md](lichii-101-200.md) — Treat firmware applet issues separately from RC1 touch validation. Test repeated tap, release and reopen. |
| LW | #201 | PR | merged | 2026-12-22 | supplemental review — Toffee fork hardware validation covers DSU battery/charge and power, headphone and volume controls. Rumble needs a Lichii sender change. Firmware behavior is specific to that fork; keep Wii U battery mapping for RC4 and independently validate before adopting Toffee values. |
| LW | #202 | PR | merged | 2026-12-22 | supplemental review — Toffee fork hardware validation covers DSU battery/charge and power, headphone and volume controls. Rumble needs a Lichii sender change. Firmware behavior is specific to that fork; keep Wii U battery mapping for RC4 and independently validate before adopting Toffee values. |
| MW | #1 | issue | open | 2021-04-10 | [donor-early.md](donor-early.md) — Use the checked-in build workflow to verify changes to the build instructions. |
| MW | #2 | issue | closed | 2021-04-07 | [donor-early.md](donor-early.md) — Run a clean Docker build when changing path layout or build tooling. |
| MW | #3 | issue | closed | 2021-04-13 | [donor-early.md](donor-early.md) — Verify the exact GFE version and host protocol if the failure returns. RC1 session tests use a mock host. |
| MW | #4 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Capture host and console logs during sustained motion and compare runs at the hardware baseline. |
| MW | #5 | issue | closed | 2022-03-19 | [donor-early.md](donor-early.md) — The session tests exercise controller-mask logic. Verify the selected Sunshine input backend and each controller on a Wii U. |
| MW | #6 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — If the screen goes blank again, collect the host version and matching client and host logs. |
| MW | #7 | issue | closed | 2022-02-06 | [donor-early.md](donor-early.md) — Menu tests cover the mouse settings. Verify cursor motion, clicks and dragging on the GamePad. |
| MW | #8 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Record the GFE version and display state if capture fails. Use the same scene with Sunshine to isolate host behavior. |
| MW | #9 | PR | merged | 2022-02-23 | [donor-early.md](donor-early.md) — Menu and session tests cover navigation and startup flows. Check TV, touchscreen mouse modes and autoconnect on hardware. |
| MW | #10 | issue | closed | 2022-05-11 | [donor-early.md](donor-early.md) — Confirm that RC1 launches the same app name shown by the Sunshine host. |
| MW | #11 | issue | closed | 2022-07-18 | [donor-early.md](donor-early.md) — Test the current package in Aroma. Retain the Mii Maker workaround for legacy HBL launches if it still reproduces. |
| MW | #12 | issue | closed | 2022-02-24 | [donor-early.md](donor-early.md) — Repeat the Aroma startup smoke test after platform or runtime changes. |
| MW | #13 | issue | open | 2024-02-20 | [donor-early.md](donor-early.md) — The host config suite checks eight invalid inputs and accepts three valid ones. Verify DNS resolution on Wii U. |
| MW | #14 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Check the active display and capture path on the host if the stream fails with the PC monitor off. |
| MW | #15 | issue | closed | 2022-05-09 | [donor-early.md](donor-early.md) — Session tests cover the controller mask. Verify that four physical pads appear separately at the host. |
| MW | #16 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Use a low-resolution stream when testing this workaround and check whether it meets the input-only use case. |
| MW | #17 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Reproduce on the wired hardware baseline and capture both logs. Host session tests cover the client lifecycle. |
| MW | #18 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Check held HOME and the L + R + Minus chord separately on Wii U using the same Steam inputs. |
| MW | #19 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Run repeated Wii U reconnects and collect the decoder and network counters if a session locks up. |
| MW | #20 | issue | closed | 2026-01-30 | [donor-early.md](donor-early.md) — Select the Steam app entry from the RC1 app list and confirm the exact Sunshine app launches. |
| MW | #21 | issue | open | 2024-03-19 | [donor-early.md](donor-early.md) — The host session test checks the enabled launch flag and the stream audio callback. Listen to the host and GamePad separately with each setting. |
| MW | #22 | issue | open | 2022-07-23 | [donor-early.md](donor-early.md) — Menu tests cover local pairing flow. Check host-side PIN acceptance with the affected GFE version. |
| MW | #23 | issue | open | 2022-08-30 | [donor-early.md](donor-early.md) — Host session tests check the enabled flag and the default disabled flag at launch. Compare host and GamePad playback using the same sink and a fresh session for each setting. |
| MW | #24 | issue | closed | 2022-09-06 | [donor-early.md](donor-early.md) — Record firmware and loader versions if startup freezes on current hardware. |
| MW | #25 | issue | open | 2023-03-04 | [donor-early.md](donor-early.md) — Capture the switch topology and connection logs if the problem recurs. Localhost tests cover the network code path. |
| MW | #26 | issue | closed | 2023-03-02 | [donor-early.md](donor-early.md) — Menu tests cover mode selection. Check the center, corners and dragging on the GamePad. |
| MW | #27 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Use the wired hardware baseline and collect host and client logs at the startup failure. |
| MW | #28 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Run sustained motion and repeated reconnects on the hardware baseline, then vary bitrate independently. |
| MW | #29 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Compare the same Steam Big Picture scene through Sunshine if the flashing recurs. |
| MW | #30 | issue | open | 2024-02-20 | [donor-early.md](donor-early.md) — Menu tests cover changes and persistence. Check saved settings after an Aroma restart. |
| MW | #31 | PR | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Verify host terminology and app selection when testing an installed Sunshine version. |
| MW | #32 | issue | closed | 2023-04-12 | [donor-early.md](donor-early.md) — Session tests cover controller configuration. Launch the package and navigate its menus using only a Pro Controller. |
| MW | #33 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Pair a fresh RC1 WUHB install under Aroma, then restart and verify the saved pairing. |
| MW | #34 | issue | open | 2026-12-03 | [donor-early.md](donor-early.md) — Verify address, port and network isolation, then collect matching sanitized logs from the host and Wii U. |
| MW | #35 | issue | closed | 2023-05-30 | [donor-early.md](donor-early.md) — If the problem returns, verify that RC1 reconnects after the gateway and DHCP recover. |
| MW | #36 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Session tests cover client error handling. Capture the host and console logs and vary bitrate independently if the error recurs. |
| MW | #37 | issue | open | 2024-02-20 | [donor-early.md](donor-early.md) — Compare both clients against the same host and collect a sanitized log from the failing Wii U session. |
| MW | #38 | issue | open | 2025-10-13 | [donor-early.md](donor-early.md) — Check L and R separately on both controller types before closing the issue. |
| MW | #39 | issue | open | 2024-08-02 | [donor-early.md](donor-early.md) — Pad tests cover motion conversion and encoding. Verify all axes and drift on Wii U with a compatible emulator. |
| MW | #40 | issue | closed | 2023-09-05 | [donor-early.md](donor-early.md) — Verify the RC1 WUHB installs and launches from the Aroma menu. |
| MW | #41 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Measure frame drops, frame pacing and bitrate during a repeatable scene using the hardware plan. |
| MW | #42 | issue | open | 2024-02-20 | [donor-early.md](donor-early.md) — Check on hardware that Steam Guide combinations pass through as intended and the local chord exits cleanly. |
| MW | #43 | issue | closed | 2024-02-20 | [donor-early.md](donor-early.md) — Verify the packaged RC1 entry appears and launches from that menu. |
| MW | #44 | issue | closed | 2024-01-25 | [donor-early.md](donor-early.md) — Check the configured backend and verify that Windows sees the expected virtual pad before starting the game. |
| MW | #45 | issue | closed | 2024-02-23 | [donor-early.md](donor-early.md) — If the error recurs, capture the code and sanitized host setup details. Session tests cover general launch errors. |
| MW | #46 | issue | open | 2026-02-14 | [donor-recent.md](donor-recent.md) — Config and menu fixtures cover selection. Compare near-black and near-white steps plus letterbox black on GamePad and TV to detect clipping or range mismatches. |
| MW | #47 | issue | open | 2024-03-01 | [donor-recent.md](donor-recent.md) — The host pairing suite creates a temporary identity, reloads it and tests oversized, malformed and incomplete files. Exercise fresh and reused pairing on console, then isolate a malformed disposable fixture and check the visible error. |
| MW | #48 | issue | closed | 2024-03-10 | [donor-recent.md](donor-recent.md) — Config tests reject misaligned values. Recheck the default on ordinary Ethernet, then compare an intentionally low-MTU path and correlate the first socket error with packet size. |
| MW | #49 | issue | open | 2024-04-18 | [donor-recent.md](donor-recent.md) — The session harness models a graceful host stop. Compare a 15-minute Sunshine control with 720p30 at 5000 kbps and record whether a host quit or an unrelated drop precedes the message. |
| MW | #50 | issue | closed | 2024-04-29 | [donor-recent.md](donor-recent.md) — If a legacy host is available, compare the reported low-resolution setup with the same path under Sunshine and collect the first failing stage. |
| MW | #51 | issue | open | 2025-12-27 | [donor-recent.md](donor-recent.md) — Menu and config fixtures cover selection. Test taps, pointer movement, drag and release with a real stylus on the Moonlight route. |
| MW | #52 | issue | open | 2024-05-06 | [donor-recent.md](donor-recent.md) — Menu fixtures exercise many, empty and unavailable app lists. Check titles and launch through a current Sunshine app list on console. |
| MW | #53 | issue | open | 2024-05-08 | [donor-recent.md](donor-recent.md) — The media harness exercises both timer thresholds. Test the chord, HOME and a partial chord on physical controllers and confirm the default keeps the app running. |
| MW | #54 | issue | open | 2024-05-15 | [donor-recent.md](donor-recent.md) — During a wired bitrate sweep log burst losses, decoder load and draw timing before attributing a high-rate failure to the adapter. Adapter capacity remains unmeasured. |
| MW | #55 | issue | open | 2024-06-05 | [donor-recent.md](donor-recent.md) — Media tests cover malformed data and IDR requests. Test Linux Sunshine with hardware and software H.264 while opening and closing the same app and tracking encoder, decode and display events. |
| MW | #56 | PR | open | 2026-02-14 | [donor-recent.md](donor-recent.md) — Config and menu fixtures cover both choices. Repeat a clipping pattern and compare letterbox black during the same SDR scene at both settings. |
| MW | #57 | issue | open | 2024-10-31 | [donor-recent.md](donor-recent.md) — The session harness models startup failure. Test standard ports and a fresh pairing on the affected Linux host. Custom control ports remain unsupported and the original cause remains open. |
| MW | #58 | issue | open | 2024-12-26 | [donor-recent.md](donor-recent.md) — Config validation, menu editor and mocked status retry cover client paths. Try a reachable host and an isolated guest-network path to distinguish wrong address from network isolation. |
| MW | #59 | issue | open | 2025-12-27 | [donor-recent.md](donor-recent.md) — Config and menu fixtures cover host selection and persistence. Pair with two real hosts, save a default, relaunch and resume sessions on both. |
| MW | #60 | issue | open | 2025-02-25 | [donor-recent.md](donor-recent.md) — Media fixtures exercise strength, filtering and stop. Test supported Sunshine controller feedback, zero command, timeout and disconnect on a physical GamePad. |
| MW | #62 | issue | closed | 2024-12-24 | [donor-recent.md](donor-recent.md) — Config and menu editor fixtures cover client state. On macOS, refresh the active LAN IPv4 after adapter changes, retry discovery and record any separate OS permission failure. |
| MW | #63 | issue | open | 2024-12-31 | [donor-recent.md](donor-recent.md) — Menu fixtures cover the selector. Check stylus-to-cursor placement at all four corners and compare relative and absolute handling. |
| MW | #64 | issue | open | 2025-12-27 | [donor-recent.md](donor-recent.md) — The session harness models both failure paths. On the affected host, select Desktop then the exact Big Picture entry and compare Sunshine launch logs. |
| MW | #65 | PR | open | 2025-02-27 | [donor-recent.md](donor-recent.md) — Config and menu fixtures exercise repeated keys, default save/reload and switching. Test two paired hosts and power-cycle persistence. |
| MW | #66 | issue | open | 2025-03-14 | [donor-recent.md](donor-recent.md) — Media fixtures exercise both shortcuts. Use the same host session to verify local stop, retained app and resume on console. |
| MW | #67 | issue | open | 2025-05-30 | [donor-recent.md](donor-recent.md) — Media tests cover bounded queues and IDR recovery. Sweep rates on a fixed scene, compare wired and wireless paths and H.264 encoders, and record the first loss or corruption event. |
| MW | #68 | issue | open | 2025-04-15 | [donor-recent.md](donor-recent.md) — The media suite covers TV suppression. To evaluate the requested direction, add TV-only rendering with an independently active input worker and compare draw timing with both displays active. |
| MW | #69 | issue | closed | 2026-08-22 | [donor-recent.md](donor-recent.md) — Menu and session fixtures cover the client paths. Change a test host's DHCP address, recover through the editor, and verify paired state and app lookup. |
| MW | #70 | issue | open | 2025-06-19 | [donor-recent.md](donor-recent.md) — The session harness simulates graphics and client initialization failures. Compare a clean Aroma boot and a reused SD profile, recording the last stage reached and whether audio was already initialized. |
| MW | #71 | issue | closed | 2025-06-28 | [donor-recent.md](donor-recent.md) — Media and DSU pad tests cover local routing and pad mapping. Test Sunshine's virtual controller and native touch support separately, beginning with ordinary Moonlight input. |
| MW | #72 | issue | open | 2025-07-08 | [donor-recent.md](donor-recent.md) — Session and telemetry fixtures cover error handling. Start with the wired baseline and collect the earlier of the host event or the client timeout across cold and repeated starts. |
| MW | #73 | PR | closed | 2025-09-02 | [donor-recent.md](donor-recent.md) — DSU pad fixtures cover sensor values and axes. Check stationary gravity and known rotations in an emulator. Direct Sunshine motion remains separate work. |
| MW | #74 | issue | closed | 2025-08-04 | [donor-recent.md](donor-recent.md) — Build documentation uses a clean pinned container. Re-run a clean build after switching checkout paths, then test a current local devkitPro toolchain independently. |
| MW | #75 | PR | merged | 2025-10-13 | [donor-recent.md](donor-recent.md) — Verified the mapping in the normal controller source. On Classic and Classic Pro hardware, check each bumper and trigger independently and document any need for analog travel. |
| MW | #76 | issue | open | 2026-02-02 | [donor-recent.md](donor-recent.md) — Repeat one session at baseline and one with only bitrate changed, then compare error and first loss timing against the host log. |
| MW | #77 | issue | open | 2025-10-14 | [donor-recent.md](donor-recent.md) — DSU pad fixtures cover sensor transforms. Verify emulator discovery, axis direction, scale and neutral state after disconnect on hardware. |
| MW | #78 | issue | open | 2025-11-22 | [donor-recent.md](donor-recent.md) — Config and menu fixtures cover empty and malformed addresses. First-run test without a profile, then save, reboot and confirm the accepted IPv4. |
| MW | #79 | PR | merged | 2025-11-26 | [donor-recent.md](donor-recent.md) — Source review covers both call sites. Compile a clean WUHB against the pinned SDK and then a recent system WUT to detect ABI declaration regressions. |
| MW | #80 | issue | open | 2025-12-27 | [donor-recent.md](donor-recent.md) — Menu and session fixtures cover app selection and missing titles. Verify with a Sunshine profile containing Desktop and a differently named Steam entry. |
| MW | #81 | issue | closed | 2025-12-11 | [donor-recent.md](donor-recent.md) — Check final release links and archive entries for the exact Wii U filename, and compare the WUHB with its package checksum. |
| MW | #82 | PR | open | 2025-12-14 | [donor-recent.md](donor-recent.md) — Verified at source intake. A future host-facing design needs opt-in capture, session cleanup and a complete host receive and playback test. |
| MW | #83 | issue | open | 2026-01-24 | [donor-recent.md](donor-recent.md) — The session harness covers the opt-in quit request. On Sunshine confirm resume with the default, then verify app exit and restoration of the host display mode using quitappafter and a matching host profile. |
| MW | #84 | issue | open | 2026-01-27 | [donor-recent.md](donor-recent.md) — The session fixture models reconnect and the media harness exercises frame ownership. Reconnect at least three times without relaunching the client and confirm fresh pictures on both screens. |
| MW | #85 | PR | merged | 2026-02-14 | [donor-recent.md](donor-recent.md) — Config and menu fixtures cover mode selection. Test single-finger scrolling and hold on a compatible host, and release after reconnect. |
| MW | #86 | issue | open | 2026-09-22 | [donor-recent.md](donor-recent.md) — Config fixtures cover a multiword app and a quoted save/reload. Match a multiword Sunshine title and launch it from config and menu. |
| MW | #87 | issue | open | 2026-04-14 | [donor-recent.md](donor-recent.md) — Compare the game transition with automatic local routing and the wired baseline, then change only routing or capture mode. Correlate the transition with frame and encoder events. |
| MW | #88 | issue | closed | 2026-04-19 | [donor-recent.md](donor-recent.md) — Package verification can establish format and contents. Launch from a normal Aroma cold boot and verify menu visibility and the first configuration screen. |
| MW | #89 | issue | open | 2026-05-27 | [donor-recent.md](donor-recent.md) — Compare repeatable taps and deliberate drags in affected games and a desktop control. The host test covers contact jitter, crossing the radius, native release and invalid samples. Compare 0 and 6 on the console. |
| MW | #90 | issue | open | 2026-12-13 | [donor-recent.md](donor-recent.md) — The session fixture simulates a failed status request and subsequent retry. Verify with the current Sunshine build on conventional ports and compare with a deliberately moved host before considering custom ports. |
| MW | #91 | PR | closed | 2026-09-22 | [donor-recent.md](donor-recent.md) — Config fixtures cover the parser change. The pinned toolchain linked cleanly. Retest any newer devkitPro curl that declares Brotli dependencies. |
| MW | #92 | PR | open | 2026-09-22 | [donor-recent.md](donor-recent.md) — Config fixtures exercise those parser and round-trip cases. Verify one actual multiword Sunshine application can start after a console save and restart. |
| SL | #1 | issue | open | 2026-10-30 | [donor-steam-relay.md](donor-steam-relay.md) — #1 asks where to report tested devices. Record Wii U results only after physical testing. |

## Coverage and limitations

The refreshed index contains 91 Moonlight Wii U items, 202 Lichii items and one Steam Link report: 294 records total. Lichii #201 and #202 are supplemental review notes added after the earlier 1–200 tables. Moonlight #61 is absent: the earlier review found no retrievable public record, so its title, state and contents remain unknown. The earlier comment-count check also found one unavailable comment each for Moonlight #60 and #64; those comment contents remain unknown. Counts describe the reviewed public tracker snapshot and are not a claim that every line of donor code was audited.

The Lichii #83 comment update was reviewed separately. Toffee fork observations are firmware-specific; RC4 keeps Wii U battery mapping until independent validation. Toffee battery/charge and power/headphone/volume tests succeeded; rumble still needs a Lichii sender change. These results do not establish Wii U behavior.

Codes: MW = GaryOderNichts/moonlight-wiiu; LW = Mendeln00/lichii-wiiu-gamepad; SL = JoaoGabrielSantosFranco/steamlink-muos.
