# Moonlight Wii U · NG R1

**Start with the [DSU relay guide](docs/relay.md).** DSU and motion default to off. This branch is an experimental follow-up to T01.

A wired GamePad test build based on [GaryOderNichts/moonlight-wiiu](https://github.com/GaryOderNichts/moonlight-wiiu/tree/760e776193f942b7d407028a8389a4f30a9331f2). Targets 854 × 480 at 60 FPS. **Hardware validation is pending.** This is an independent build.

![Desktop render of the session menu using a substitute font](docs/preview.png)

## First launch

Use the [NG R1 executable](releases/NG-R1/moonlight-ng-r1.wuhb) with Aroma. The T01 binary is retained as a control.

1. Keep a backup of your current executable and configuration. Copy the WUHB to `sd:/wiiu/apps/moonlight/moonlight-ng-r1.wuhb`. Keep your existing `keys/` folder. This build shares pairing keys with T01 and reads its own moonlight-ng.conf file.
2. Launch **Moonlight NG R1** with Aroma. The first run can create keys. If there is no configuration file, press **Y** to edit the host IPv4 address. Left and right select the octet, up and down adjust by one and L/R adjust by ten. A applies and connects. Use a trusted local network.
3. Press **A** to pair and enter the displayed PIN in Sunshine. After pairing use **X** to choose an app. If a game is already running, A resumes it. End the host session before switching to another app.
4. Press **−** on Home to save to SD. Press **A** to play. Hold **L + R + −** for 0.75 seconds or **HOME** for three seconds to disconnect. By default the game stays open. Disconnect normally before leaving the app so logs can finish writing.

## Editing the profile

Press **+** on Home. L/R switches between Stream, Tuning and Controls. Up/down moves through the list. Left/right changes a value. A applies settings for this run, + applies and saves, B discards pending edits. The menu uses buttons, not touchscreen navigation. Touch input remains available during streaming.

The [commented configuration](moonlight.conf) documents every parsed option. Repeat `address` to store up to eight hosts. L/R on Home changes the selected host, then A connects. All hosts share the current settings. Save the example as moonlight-ng.conf in the Moonlight app directory. The old external host-override directory is ignored. Saving normalizes the file, resolves automatic bitrate to a number, groups comments at the top and drops unknown entries. Keep a separate backup for switching back to stock. The previous save is kept as `moonlight-ng.conf.bak`.

## Measurements

Detailed overlay and per-frame SD logging are enabled by default for this test build. Log files live in `sd:/wiiu/apps/moonlight/logs/`. Copy the matching summary, events and frames CSVs to a computer and run the inspector with Python 3.8 or newer.

```sh
python3 tools/inspect_logs.py /path/to/logs
```

See [telemetry fields](docs/telemetry.md), [hardware test plan and upstream review](docs/hardware.md) and [original upstream notes](docs/upstream.md). The image above is a host-side render with DejaVu Sans. The console uses its system font.

## Build and verify

The source includes the pinned common library and ENet. No submodule download is required. The tested toolchain is devkitPPC r45, GCC 13.2.0 and WUT from the upstream builder image. The digest below specifies the Linux x86-64 image used for this build. Apple Silicon Docker users need amd64 emulation.

```sh
docker run --rm --platform linux/amd64 -v "$PWD:/project" -w /project \
  garyodernichts/moonlightbuilder@sha256:ea2e20e7316bc11305cfbf53c1650489204b4280ed0f0ae528ac1c22b4278b9b \
  sh -c 'make clean && make -j4 dist'
python3 tools/verify_wuhb.py moonlight.wuhb --rpx moonlight.rpx
```

On a suitably configured devkitPro machine use `make clean && make -j4 dist`. The executable is built in the root. Copy only the WUHB for Aroma. The make dist target emits an example config alongside the NG WUHB.

Host tests use a C11 compiler and Python 3 on Linux. The optional menu test also uses FreeType development headers, DejaVu Sans, Expat and the compiler sanitizers. They use mock console APIs.

```sh
sh tests/config/run.sh
python3 tests/media/run.py
python3 tests/telemetry/test.py
bash tests/menu/run.sh
python3 tests/dsu/test_wire.py
sh tests/dsu_net/run.sh
sh tests/dsu_pad/run.sh
```

## Source and credits

The original Wii U client, Moonlight Embedded, Moonlight common, GameStream library, ENet, fonts/shaders and their contributors retain their respective copyrights. See [LICENSE](LICENSE) and the bundled notices. T01 and NG changes are GPL-3.0-or-later where applicable.

- [moonlight-common-c at 046c231b](https://github.com/moonlight-stream/moonlight-common-c/tree/046c231b337e6567f06ace231c9c9e790d549ad7) includes local Wii U receive-buffer reporting, optional video buffer sizing, FEC recovery logging without synthetic loss, and a bounds check for the Opus channel map.
- [ENet at 0032f5e7](https://github.com/cgutman/enet/tree/0032f5e750bda820fb90b25f99af65fc07ca978a) is bundled under that dependency.
