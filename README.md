# Moonlight Ultimate RC3.1 for Wii U

[Roadmap through 1.0](docs/ROADMAP-1.0.md) · [Reading performance reports](docs/analysis.md) · [Candidate checks](docs/candidates.md)

**One Aroma app for Sunshine, optional DSU input and experimental Steam Remote Play.** A uses the selected host protocol. For a flat configuration A uses Sunshine and ZR uses a separately paired Steam host. Start with the [WUHB](releases/Ultimate-RC3.1/moonlight-ultimate-rc3.1.wuhb) and the [wired test plan](docs/hardware.md).

[Steam pairing](docs/steam.md) · [Lichii and DSU](docs/relay.md) · [Host tests and coverage](docs/candidates.md) · [294 donor issues and PRs](docs/donor-register.md)

A wired GamePad test build based on [GaryOderNichts/moonlight-wiiu](https://github.com/GaryOderNichts/moonlight-wiiu/tree/760e776193f942b7d407028a8389a4f30a9331f2). Targets 854 × 480 at 60 FPS. **Hardware validation is pending.** This is an independent build.

![Desktop render of the session menu using a substitute font](docs/preview.png)

## System controls

RC3.1 uses a light system-style interface throughout the launcher, menus and in-stream controls. From Home press **Y** to edit the host. Tilt the left stick for speed control, hold **ZL/ZR** to accelerate, or drag an octet. **Y** cycles suggestions. **+** opens a numeric keypad for all four fields. **X** opens the host keyboard with offline completion. Verify the proposed number before connecting.

![IPv4 wheels and suggestions on a simulated LAN](docs/ip-wheels.png)

[Reusable editor](docs/ip-editor.md) · [UI library](docs/system-ui.md) · [Standalone sample](samples/ip_editor/README.md)

## First launch

Keep RC2 and a flat copy of moonlight-ng.conf for comparison. Back up the entire app folder before trying the new sectioned format. Do not load a sectioned file in an earlier build. The SD package supplies an example and leaves live configuration alone.

1. Keep a backup of your current executable and configuration. Copy the WUHB to `sd:/wiiu/apps/moonlight/moonlight-ultimate-rc3.1.wuhb`. Keep your existing `keys/` folder. Never share the keys folder.
2. Launch **Moonlight RC3.1** with Aroma. The first run can create keys. If there is no configuration file, press **Y** to edit the host IPv4 address. Left and right select the octet, up and down adjust by one and L/R adjust by ten. A applies and connects. Use a trusted local network.
3. Press **A** to pair and enter the displayed PIN in Sunshine. After pairing use **X** to choose an app. If a game is already running, A resumes it. End the host session before switching to another app.
4. Press **−** on Home to save to SD. Press **A** to play. Hold **L + R + −** for 0.75 seconds or **HOME** for three seconds to disconnect. By default the game stays open. Disconnect normally before leaving the app so logs can finish writing.

## Editing the profile

Press **+** on Home. L/R switches between Stream, Tuning and Controls. Up/down moves through the list. Left/right changes a value. A applies settings for this run, + applies and saves, B discards pending edits. Tap the primary button, footer actions or rows to navigate. In the address editor press X for the keyboard. Type with the D-pad and X or tap keys. Y deletes a character, minus clears the field and A applies. The app grid displays six titles at a time. Use L/R to turn pages and A to select the focused card.

[Profiles and presets](docs/profiles.md) · [Quick controls](docs/quick.md) · [Wake on LAN](docs/wake.md)

During play, press **L + R + Plus**, then release. The quick panel offers resume, overlay visibility, local volume and disconnect. Its Disconnect action always leaves the host app running. On Sunshine only, Quit host app opens an extra X confirmation. The original disconnect shortcut still follows `quitappafter`.

Optional local artwork goes in `artwork/<numeric-app-id>.png` under the app directory. Supply square PNGs up to 1024 × 1024. The grid caches six 84 × 84 images per page. Hosts with matching app IDs share artwork. Missing or invalid images fall back to initials. ZL sends a single local wake packet for a previously seen address if the host supplied a usable MAC. Keep the local runtime folder private.

The [commented configuration](moonlight.conf) documents every parsed option. Repeat `address` to store up to eight hosts. L/R on Home changes the selected host, then A connects. Flat addresses share settings. A sectioned file can use different apps, protocols and presets for each machine. Save the example as moonlight-ng.conf in the Moonlight app directory. The old external host-override directory is ignored. Saving normalizes the file, resolves automatic bitrate to a number in flat files, groups comments at the top and drops unknown entries. Keep a separate backup for switching back to stock. The previous save is kept as `moonlight-ng.conf.bak`.

## Measurements

Detailed overlay and per-frame SD logging are enabled by default for this test build. Log files live in `sd:/wiiu/apps/moonlight/logs/`. Copy the matching summary, events and frames CSVs to a computer and run the inspector with Python 3.8 or newer.

```sh
python3 tools/inspect_logs.py /path/to/logs --seconds 60 --html report.html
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

On a devkitPro machine use `make clean && make -j4 dist`. The output contains the WUHB and an example config. For host checks run `bash tests/rc.sh` with the dependencies in the [candidate guide](docs/candidates.md). This suite uses local fixtures and a loopback peer.

## Source and credits

The original Wii U client, Moonlight Embedded, Moonlight common, GameStream library, ENet, fonts/shaders and their contributors retain their respective copyrights. See [LICENSE](LICENSE) and the bundled notices. T01, NG and RC3.1 changes are GPL-3.0-or-later where applicable.

- [moonlight-common-c at 046c231b](https://github.com/moonlight-stream/moonlight-common-c/tree/046c231b337e6567f06ace231c9c9e790d549ad7) includes local Wii U receive-buffer reporting, optional video buffer sizing, FEC recovery logging without synthetic loss, and a bounds check for the Opus channel map.
- [ENet at 0032f5e7](https://github.com/cgutman/enet/tree/0032f5e750bda820fb90b25f99af65fc07ca978a) is bundled under that dependency.
- [steamlink-muos](https://github.com/JoaoGabrielSantosFranco/steamlink-muos/tree/fa5fe730d7889325d30c55dd0c634f4c0e2e7774) by João Gabriel Santos Franco supplies MIT-licensed transport and pairing code. See [license](third_party/steamlink/LICENSE) and [tracking instructions](experimental/steam/README.md).
- [Lichii Wii U GamePad](https://github.com/Mendeln00/lichii-wiiu-gamepad) informed the independent DSU implementation. No Toffee firmware or host emulator is bundled.
