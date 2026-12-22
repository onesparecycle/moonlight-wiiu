# Ultimate RC1 validation

The WUHB is a candidate for physical testing. On 22 December 2026 two clean builds on the same Linux machine produced identical WUHB bytes. The second build used a Git source archive in a different directory without a .git checkout. The package check compared the embedded RPX to the linker output and verified the ELF32 big-endian PowerPC header, directory bounds, metadata and three compressed images.

## Automated checks

| Area | Observed result |
|---|---|
| Menu | One pass renders 340 frames and checks 8,935 labels. The suite ran once with sanitizers and again with GCC coverage. The host preview matches the checked-in image. |
| Coverage | menu.c executed 422 of 422 instrumented lines and took 383 of 390 branch outcomes (98.21%). The tested font.c canvas code executed 141 of 141 lines and took 115 of 130 outcomes (88.46%). |
| Launch and stop | 24 scripted main-loop cases include failed startup, pairing, application selection, resume, host audio flag, early callback, local and remote stop, DSU error and retry, reentry into Steam, and exiting during a stream. Network, SDL and graphics calls in this suite use test doubles. |
| Config and credentials | Round trip, backup restore, invalid lines, multiple hosts, spaces, quotes, IPv4/DNS validation, legacy pointer mode, synthetic Steam profiles and fresh or damaged Moonlight identities passed. The pairing test creates temporary files in a private directory. |
| Media and telemetry | 400,000 synthetic frame transitions, reference recovery, FIFO and newest-frame modes, audio queue limits, rumble, disconnect shortcuts, stale input and a 240,000-event telemetry stress run with loss accounting passed. |
| DSU and touch | Wire vectors, a local UDP subscriber, expiry and reconnect, neutral reports, GamePad mapping, touch jitter and release passed. |
| Steam | 200,000 synthetic queue submissions accounted for. The UDP loopback peer exercised the production session implementation through control negotiation, packet delivery and shutdown. A separate lifecycle test exercised the real session owner with simulated SDK and transport calls. OpenSSL and mbedTLS exchanged synthetic LAN and control messages both ways. |
| Desktop helper | Linux compilation and argument rejection passed. No live Steam PIN or external pairing was attempted. |

### Reproduce

Use a Linux host with GCC, gcov, Python 3, pthreads, GNU timeout, pkg-config, FreeType development headers, DejaVu Sans, Expat, OpenSSL development headers, and ImageMagick for optional PNG capture. Set MBEDTLS_DIR to a built mbedTLS 2.28.3 tree containing include/ and library/libmbedcrypto.a and library/libmbedx509.a. The Wii U build uses the SDK libraries in the [build instructions](../README.md).

```sh
bash tests/rc1.sh /tmp/rc1-previews
sh tools/steam-pair/build.sh
sh experimental/steam/check.sh --ppc
make clean && make -j4 dist
python3 tools/verify_wuhb.py moonlight.wuhb --rpx moonlight.rpx
(cd releases/Ultimate-RC1 && sha256sum -c SHA256SUMS)
```

The runner uses address and undefined-behavior sanitizers on selected native suites. LeakSanitizer was disabled because of the test environment's ptrace restriction. Malformed-config diagnostics during the tests are intentional. The measured coverage applies to the host-compiled menu and canvas code. Simulated input and a substitute font cannot validate Wii U font metrics, GX2, physical controls or display readability.

## Review assignments

Three Astra reviews covered menu implementation, layout/navigation tests and application lifecycle. Three Luna reviews covered early Moonlight history, Lichii and Steam intake, and loopback transport. Three Terra reviews covered visual inspection, pad/profile boundaries and Steam teardown. Additional Sol reviews covered recent Moonlight changes, both halves of Lichii history and pointer behavior. The [issue register](donor-steam-relay.md) records applicability separately from test results.

## Required physical checks before promotion

1. Cold boot Aroma, pair with Sunshine, save and reload, disconnect twice and switch hosts. Confirm that existing keys and unrelated apps survive. Verify HOME and the alternate chord.
2. Follow the [wired 480p60 procedure](hardware.md). Compare 15 minutes of continuous motion with the same scene on T01. Repeat with logging reduced to distinguish SD overhead. Check speaker audio, TV, handheld and physical input separately.
3. Exercise [DSU](relay.md) with one real receiver and check pad zero, corners, signs and release. Repeat with motion disabled. For [Steam](steam.md), pair, negotiate H.264, confirm real picture, sound, pad response and reconnect. Repeat on each target host platform.

The tests establish host-side behavior and build integrity. Physical decoding, firmware behavior, sustained 60 fps, controller-to-photon latency, the host PIN flow and interoperability with actual Sunshine, Steam, Lichii, Windows and Apple Silicon machines remain unverified.
