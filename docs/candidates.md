# Release candidate testing

## RC2

Build the PowerPC binary and verify the embedded executable and metadata using the commands in [README](../README.md). Run `bash tests/rc.sh` from the checkout. Use the dependencies in the [RC1 validation notes](validation.md), plus the system libcurl development files. The tests bind ephemeral loopback ports. They use synthetic media and identities.

The RC2 suite exercises missing, delayed, invalid and matched decoder callbacks, 400,000 texture transitions, rate-limited keyframe requests, stale controller release, empty telemetry windows, interrupted HTTP with a loopback cleanup request, reconnect, failed launch and host-initiated stop. The Steam mock verifies audio continues while the video submit function is blocked. The menu harness renders 340 frames and checks 8,935 labels per pass. The donor checker compares the offline register with the sanitized tracker index.

For a real trial, back up the existing app folder. Use RC2 with the same flat config as RC1. Keep the protocol and source fixed. Run a continuous motion sequence for at least 75 seconds on wired Ethernet with a 60 Hz host. Save a clean disconnect, repeat twice, then change one option at a time. Compare per-window logs and a high-speed camera recording. No hardware FPS, latency, artwork, wake, pairing or stability result has been recorded here.

```sh
python3 tools/inspect_logs.py /path/to/logs --seconds 60 --html report.html
```

The inspector keeps whole summary windows that overlap the interval. Check the duration it prints. Empty windows at the end of playback after the last drawn frame are excluded from effective FPS. Check the graph and termination events separately for a terminal freeze.

## RC3

Use the same compiler and host suite. Add the libpng 16 runtime. Run `bash tests/rc.sh /tmp/rc3-previews` to capture host-rendered screens and gcov output. The renderer uses DejaVu Sans on the test host. The menu routes use scripted buttons and calibrated touch fixtures. The quick panel uses the actual drawing code over a transparent test surface. Physical screen scaling, font appearance, pen accuracy, readability and radio behavior still require a console.

| Test area | Observed host result |
|---|---|
| Menu | Each pass renders 397 frames and checks 11,042 labels for bounds, visibility and overlap. The app grid, keyboard, menu, quick panel and quit confirmation are included. |
| Instrumented lines | In the menu harness, menu.c reached 562/562, menu_touch.c 14/14 and font.c 150/150. Branch outcomes taken in menu.c reached 93.44%. Coverage applies only to the instrumented files in this host run. |
| Local controls | Separate tests check repeated buttons, release gating, disabled overlay, gain limits, concurrency and suppression across Steam, DSU, Moonlight, view only, touch and external pads. The media fixture covers idle and normally spaced frames. |
| Config and storage | Named defaults, missing addresses, invalid protocols, backup recovery, flat compatibility and per-host save/reload passed. PNG tests include invalid dimensions, corrupt files and page cache invalidation. The wake test intercepts the packet instead of sending a broadcast. |
| Recovery | A host drop must leave the app running. The panel disconnect overrides quit-on-exit. A confirmed quit closes the app only on the Sunshine path. Cancellation is cooperative. A failed cleanup may leave pairing pending on the host. |

### First physical trials

1. Compare RC2 and RC3 with exactly the same flat config. Verify the four corners, gradients, audio and a stable moving sequence. Exit through the quick panel while holding a direction, then reconnect. Measure with the overlay hidden and then shown.
2. Select two named profiles with different apps and protocols. Switch back and forth, save, restart and verify the correct app, controller route, audio values and active host. Keep a flat backup for RC2.
3. Exercise the keyboard using only the D-pad and then only the stylus. Turn app pages with L/R and footer taps. Check that bad artwork cannot block selection. Verify the named PC wakes on a trusted LAN after ZL. Wake delivery is unverified until the PC responds.
4. Test quick controls during a deliberate host video stall. After 100 ms without a draw, the client can show the panel over a blank background. The game continues while the menu is open. Inspect the host for input leaks and confirm the screen clears properly on resume.
5. The Steam, relay and TV presets are trials. Verify real pairing, audio, input, video and recovery on the intended device before relying on them. Keep experimental settings disabled if a required check fails.

## RC3.1 · System controls and fast address entry

This build keeps the RC3 configuration format. The light theme is the only menu theme. The launcher artwork is original. The [editor guide](ip-editor.md) describes the portable controls, the touch targets and their behavior. The [sample](../samples/ip_editor/README.md) runs without the Wii U SDK. The desktop images use DejaVu Sans. Final parity with the Wii U system font and controls has not been measured on the console.

The full host suite passed with 537 rendered frames and 14,395 labels per menu pass. In the coverage pass, system_ui.h reached 97/97 instrumented lines, ip_view.c reached 98/98, font.c reached 159/159 and menu.c reached 555/557. The menu exercised 92.21% of the measured branch outcomes. These figures apply to the instrumented files in the menu harness. Separate sanitizer runs cover IP ranking, wheel timing, UI geometry, the controller adapter and the editor state machine.

### First five minutes on the official Ethernet adapter

1. Back up the entire existing app folder. Copy in the new WUHB and retain your live configuration and keys. Check the boot logo, title outline, focus rim and readable settings on TV and GamePad. Check the first and last letters of each footer button.
2. Open Y. Compare the suggested numbers with the host's address and the router's active Ethernet subnet. Check that the Wii U's own numeric address is rejected. A synthetic last octet is a starting point. Verify your actual PC address before pressing A.
3. Test a gentle stick tilt, full tilt, a quick ZR tap, a sustained ZL hold and a single-step correction. Release and check for overshoot. Drag a value through the center, lift, and select another column. Test a Pro Controller if available. A lost GamePad must not keep the other pad locked out.
4. Type 255, try 256 and correct it. Switch between all four keypad fields with L/R and touch. B should roll all changes back. On the wheels, try a public number and use B on the review screen. Avoid sending any connection to an unknown host. Use X and + to complete an existing DNS name.
5. Switch between two configured hosts with different protocols. Save and reopen. Check both addresses and the selected app. Stream from a trusted Sunshine PC, open the quick controls and disconnect. Run the wired tests above. Keep any screenshots with hostnames or PINs private.

## WarpU RC3.2 · 23 December 2026

The Linux suite passed via `bash tests/rc.sh`. With previews enabled each menu pass rendered 586 frames and checked 16,155 labels for visibility, overlap and bounds on a simulated 1280 × 720 canvas. The second pass used gcov. In the menu harness, menu.c reached 742 of 743 executable lines and 91.63% of branch outcomes. The remaining line is the address dispatch case already handled before the switch. pc_view.h reached 40 of 40 lines and 95.65% of branch outcomes. This measures the exercised UI code with a substitute font.

The session harness exercised 45 scripted paths, including lookup cancellation, DHCP changes, one-shot endpoint handoff, DSU, exit and reconnect. The parser used synthetic packets. The socket adapter sent datagrams on a redirected loopback fixture. The storage suite created two disposable Sunshine identities and checked successful migration, mismatches, interrupted copies, existing installations and rollback safeguards. AddressSanitizer and UndefinedBehaviorSanitizer ran in the instrumented suites. LeakSanitizer was disabled in this environment.

See [computer selection](computers.md) and [migration](migration.md) for hardware checks. Live multicast, Sunshine and Steam sessions, the physical SD card, touchscreen, real system font, 480p60 and input latency remain unverified on a console.

## WarpU RC3.2.1

The revised About screen passed the host suite, including 586 frames and 16,155 label checks per menu pass and 45 scripted session paths. The server tests load, save and reload both client examples with the WarpU parser. They check that Desktop and Switch can share a host address and retain separate applications and input routes. The checks also cover four encoder fragments and the Lichii application template.

To generate a portable copy of the server guide, install Python 3 and Pandoc. The optional browser tests also require Python Playwright and Chromium. Set the CHROMIUM environment variable to a browser executable to override Playwright's default.

```sh
python3 tools/server_guide.py WarpU-Server-Guide-RC3.2.1.html
sh tests/server/run.sh
python3 tests/server/guide.py
```

The browser tests use offline 390 and 1280 pixel viewports, validate local links, swap the PC and Wii U addresses, reject invalid inputs and compare each of the seven downloads with its template. These checks do not run the Windows commands, start a live Sunshine or Lichii session, or measure the GamePad.

## WarpU RC3.3

The Linux host suite passed 61 scripted session paths. Sixteen exercise the Switch library. The fixtures cover mixed application lists, a resolved local name, optional motion, DSU setup failure, loss of pairing, a competing session, a renamed game, a changed or duplicate ID, resume, return to Direct and preservation of the saved profile. The quick panel displays the live DSU lease. The UDP loopback test exercises subscription, expiry and renewed input. The log inspector distinguishes missing subscriptions from missing report totals and keeps the full relay history when the video window is shorter.

The host renderer exercised 632 frames and checked 17,357 labels per pass. The instrumented run reached 99.65% of lines in menu.c and all 36 executable lines in switch_view.h. This is coverage of the simulated menu with a substitute font. The examples below use synthetic titles and network settings.

![Switch library](switch.png)

![Switch setup](switch-setup.png)

![Subscription in Quick controls](switch-quick.png)

Run the full suite with `bash tests/rc.sh`. Seven offline tests for the Windows helper use a simulated local drive. To recreate the standalone guides use Python 3 and Pandoc. For optional browser checks install Playwright for Python with Chromium. Use CHROMIUM to select a local browser executable.

```sh
python3 tools/server_guide.py WarpU-Server-Guide-RC3.3.html
python3 tools/server_guide.py --switch WarpU-Switch-RC3.3.html
python3 tests/server/guide.py
python3 tests/server/check_mac.py
```

The guide tests verify internal navigation, address substitution and all downloadable files in offline mobile and desktop layouts. The Mac check exercises emulated browser input, release and reconnect, and channel separation in rendered Web Audio samples. These tests run without a microphone or external requests.

Physical Wii U tests are pending. Test one [Mac Desktop session](../server/macos.md) on M1 and M5 separately, then test [Lichii on Windows](../server/switch.md). Verify playing and releasing controls, all four touch corners, saved progress, clean disconnect, recovery after closing Lichii, a second game and return to Desktop. Record any mismatch between subscription state and actual game input. Confirm the PowerShell helper and generated app list on the Windows host. Measure latency with a camera.

## WarpU RC3.4

Use the [motion pattern and fixed trial](../server/trial.md) to compare the same moving scene locally and through the Wii U. The client can calculate a minute of results with the overlay alone. Summary logging is enough for the offline viewer. The [telemetry notes](telemetry.md) specify the window and units.

![Trial instructions with synthetic data](trial-first.png)

![Gap counts with synthetic data](trial-detail.png)

The Linux suite passed 61 scripted session paths and 400,000 frame ownership transitions. In each host menu pass the renderer exercised 654 frames and checked 18,012 labels. The coverage run executed 99.58% of 955 lines in menu.c. The substitute font and the test controller do not establish legibility or timing on the console.

The fixed-window tests include 60, 60000/1001 and 30 FPS, a silent window, restart, exact boundaries, short play, dropped telemetry, and a stall at the very end. A simulated 74.5-second run with 1.5 seconds of cleanup yields 59.5 measured seconds. A full window with 3540 draws yields 59.00 FPS. The browser comparison reads a file produced by the C logger. It also checks incomplete records, Steam's unused packet-size field and the offline example. See the [donor review](donor-rc34.md) for what changed in DSU.

Run the Linux suite with the same dependencies as RC3.3. Browser checks additionally use Chromium and Python Playwright. Guide generation requires Pandoc. Set CHROMIUM to the browser executable if needed.

```sh
bash tests/rc.sh ../warpu-previews
python3 tests/server/motion.py
python3 tests/server/compare.py
python3 tests/server/guide.py
python3 tests/server/check_mac.py
python3 tools/server_guide.py WarpU-Server-Guide-RC3.4.html
python3 tools/server_guide.py --switch WarpU-Switch-RC3.4.html
make clean && make -j4 dist
python3 tools/verify_wuhb.py warpu.wuhb --rpx warpu.rpx
cmp warpu.wuhb releases/WarpU-RC3.4/warpu-rc3.4.wuhb
```

On hardware, compare three matching runs per setting, try an early exit, check both displays, verify input release after restarting the trial, confirm the SD trailer agrees with the card, and measure physical button-to-screen latency. The [wired plan](hardware.md) covers host selection and reconnects.

## WarpU RC3.5

The host suite passed 64 scripted session paths and 400,000 synthetic frame transitions. The network tests exercise local UDP creation, binding, cleanup and invalid, missing or link-local addresses. The simulated menu rendered 825 frames and checked 23,242 labels per pass. The coverage run reached 99.56% of 1,138 executable lines in menu.c. See [in-app help](help.md) for what players can test themselves.

The AX mock covered two-channel output to both devices, gain, ring wrap, starvation, fallback and teardown. A replacement at the exact age threshold retains FIFO order. Beyond that boundary the client may skip an older decoded surface only when a replacement exists. The C telemetry fixture produced measurable growth in both queues. The Python and browser inspectors agree. These are synthetic inputs. Read [AX testing](audio-ax.md) and [queue telemetry](telemetry.md) before comparing hardware.

[WarpU Setup](../helper/README.md) includes five pinned packages. The downloaded release bytes matched the recorded sizes and digests. Native installation was not run. Mock tests checked Mac and Windows paths, a legacy build, an existing host, unsupported hardware, cancelled actions, protected files and backup creation. Run the test commands for RC3.4 with the new version labels and use the additional helper build instructions. The console suite includes the network and AX checks.

Before promotion, test the actual boot from Aroma, unplugged Ethernet and DHCP recovery, a wrong IP, a host with video but missing virtual input, a working Direct pad, DSU handoff, SD failure and rollback. On M1, M5 and Windows x64, verify host permissions and stereo output, complete a desktop round trip and compare three repetitions with only one option changed. Record the display and sound externally.
