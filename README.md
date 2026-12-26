<p align="center"><img src="res/iconTex.png" width="100" alt="WarpU linked screens"></p>

# WarpU · Wii U game streaming

**The GamePad was ahead of its time. Your PC can finally catch up.**

WarpU streams games and applications from a PC or Mac to a Wii U. Aroma is the primary launch path. An experimental build is available for an RPX-capable Homebrew Launcher. Your computer runs the game. The Wii U decodes the video, plays the audio and sends your controls back. The GamePad stays paired to the console. You get the good screen, real sticks and a couch.

Our mission is **best-in-class streaming for the best console**. Yes, we mean the Wii U. The first test is simple to describe and hard to pass. Pick a computer without typing its address, play at a steady 854 × 480 at 60 FPS, then put the GamePad down and come back to the same game.

**RC3.9.3 enables adaptive chroma and adds a [phone profiling kit](docs/physical-lab.md), Steam SDR hints and a live chroma comparison.** Try the [color check](docs/color.md) or [инструкцию на русском](docs/color-ru.md). The host tests pass. Sustained frame pacing and button-to-screen latency still need measurements on a real Wii U.

[Choose a package](docs/launchers.md) · [Upgrade safely](docs/migration.md) · [Settings](warpu.conf) · [Set up Sunshine](server/README.md) · [Switch via Lichii](server/switch.md) · [Credits and licenses](CREDITS.md)

![Choose a Sunshine computer in WarpU](docs/computers.png)

The separate RC3.5 host kit still applies. It includes **WarpU-Server-Guide-RC3.5.html**. Open it in your browser and choose **Get configs** to fill in the two LAN addresses locally. You can also [build and test the guide](docs/candidates.md#warpu-rc35).

## One card, fewer trips to the computer

**Plus → X → L** opens Display color. To preview the previous conversion, press **L + R + Plus** during the stream, release all three, and hold **X** on the Resume row. Use the [offline test pattern](server/color.html) from the host desktop.

**Plus → X** opens 32 settings on the GamePad. WarpU shows which options work together and offers a fix you can review. Try a draft before saving. **Down → Plus** changes language and contrast. **Left → Plus** compares three timed Desktop profiles.

[RC3.9 guide](docs/rc39.md) · [Инструкция на русском](docs/rc39-ru.md) · [Recovery](docs/recovery.md) · [Games](docs/shelf.md) · [Doctor](docs/doctor-host.md) · [Browser simulator](simulator/README.md)

**Down → ZR** opens optional LAN diagnostics. Start with [Live in inspect-only mode](docs/live.md). For an unattended series, authorize a [temporary Desktop test](docs/qa.md) on the GamePad. Background telemetry is a separate choice. [Inspect a sample session offline](server/live.html). No console is needed for the sample.

## First game tonight?

Run [WarpU Setup](helper/README.md) on your gaming PC or Apple silicon Mac. Pick **EN** or **RU**. The local wizard checks the host, offers verified Sunshine downloads, walks through controller setup, previews changes and shows private IPv4 addresses for manual pairing. The final page lets you try a button, both axes and stereo sound. System prompts and license activation stay with you. If the OS blocks the unsigned test helper, use the [manual setup guide](server/README.md).

Open the WUHB from the Wii U Menu under Aroma. Already using Homebrew Launcher? Install the [RPX package](docs/launchers.md) instead. If the computer never appears, tap **Help** or click the **right stick** on Home or Computers. WarpU checks the local socket and the console address before suggesting a next step. See [all fourteen topics](docs/help.md).

![WarpU help for a blocked local socket on a simulated Wii U](docs/help-launch.png)

If menus work but the game ignores you, try **Local pad test**. Next check **Game controls**, select **Direct** for a normal Sunshine game and try the virtual controller on the host. Windows users can open **joy.cpl**. On macOS, check Virtual HID Broker access and activation.

## Where did that frame go?

Try the [motion pattern](server/motion.html) in a browser before you touch the SD card. Press **R** for a timed run and **M** for stereo clicks. When you have the Wii U, stream the same scene. Open Quick controls, release the buttons and press **Y**. Play for 75 seconds and disconnect. On Home press **Left** for the last minute of draws, including the awkward pauses at either end.

![Host preview of the GamePad report with synthetic data](docs/trial-report.png)

Follow the [test procedure](server/trial.md) to compare runs. The [offline viewer](server/compare.html) accepts the small events CSV from Summary logging. Try its sample runs without a console. Download the HTML files and open them locally.

## From a cold start to a game

1. Back up your old app folder. On a new card copy the chosen package’s **wiiu** folder to the root. For upgrades merge individual files in `sd:/wiiu/apps/warpu/` and move old WarpU binaries off the card. Leave `warpu.conf.example` as it is. When upgrading, let WarpU create `keys/`. It can import a complete Sunshine identity, the previous NG configuration and wake records without changing the old installation. Steam records and artwork need a [separate copy](docs/migration.md).
2. Start [Sunshine](https://github.com/LizardByte/Sunshine) on a trusted LAN. Connect the Wii U over Ethernet if possible. With no host configured, WarpU opens **Computers**. Use **↑** on Home to return here. Tap a row or use the D-pad. Check the name and IP, then press **A**. **X** refreshes. **Y** opens manual setup.
3. When prompted, press **A** to pair and enter the PIN in Sunshine. **X** on Home lists applications. Pick one and press **−** on Home to save the profile to `warpu.conf`. Press **A** to play or resume.
4. During play, press **L + R + Plus**, then release. The quick panel can hide the overlay, adjust local volume or disconnect while leaving the game running. Hold **L + R + Minus** for 750 ms for the disconnect shortcut. Exit normally before removing the SD card.

## Mac with a virtual controller and system audio

On M1 or M5 with macOS 15 or later, use the [matched Sunshine and Virtual HID Broker builds](server/macos.md). Both are pre-releases. The broker requires a license. Use **Direct** in WarpU, enable the Xbox Series profile and leave Sunshine's Audio Sink blank for the Mac stereo mix. Try the [local controller and stereo check](server/check-mac.html) on the Mac during a Desktop session.

## Playing Switch games through Lichii

**Connect to a paired Windows PC, then press Right on Home.** Each Sunshine app named `Switch - <title>` gets a tile. Pick a game and press **A**. Lichii runs the game on the PC, Sunshine carries picture and sound, and WarpU sends buttons, sticks, touch and optional motion directly to Lichii over DSU. Your Desktop profile stays intact. A physical Nintendo Switch is not involved.

![Switch library with sample titles on the host renderer](docs/switch.png)

**Y** shows the DSU setup. **L + R + Plus** checks the subscription during play. To resume, reconnect and choose the running tile in Switch. [Set up one game](server/switch.md) · [Add a collection](server/lichii-apps.md) · [Troubleshoot controls](docs/relay.md)

## What we changed

| On the couch | Under the hood |
| --- | --- |
| Select a computer by name | WarpU browses Sunshine for 2.5 seconds using Bonjour. The client can resolve a saved `.local` name again after a DHCP change. No discovery task runs during a game. [Details and limits](docs/computers.md) |
| Enter an address without fighting a keyboard | Tilt the left stick to spin an octet. Hold ZL or ZR to accelerate. Tap a suggestion, drag a wheel, or open the keypad with Plus. On the host keyboard, R adds `.local`. [Reusable controls](docs/ip-editor.md) |
| Keep up to eight computers | Save an app, preset and protocol per host. Use L/R on Home to switch. ZL sends a [wake packet](docs/wake.md) when a host has supplied a usable MAC. [Profiles](docs/profiles.md) |
| Know what went wrong when a game stutters | The overlay and SD logs separate network loss, frame recovery, decoding, presentation and audio. The code also handles missing decoder callbacks, late disconnects and canceled startup. [Test plan](docs/hardware.md) |
| Put the GamePad to work | Sunshine is the default. [DSU](docs/relay.md) can route controls, touch and optional motion to a compatible emulator. [Steam Remote Play](docs/steam.md) has a separate experimental transport and desktop pairing helper. |

![WarpU home screen with the Desktop application ready](docs/preview.png)

## Who built this

We started from [GaryOderNichts’ Moonlight Wii U](https://github.com/GaryOderNichts/moonlight-wiiu/tree/760e776193f942b7d407028a8389a4f30a9331f2). That port made this project possible. Moonlight, Sunshine, steamlink-muos and Lichii each contributed something different. [Meet the people and see exactly what we used](CREDITS.md). On the console, press **↓** on Home, then **A**.

**Human-led, AI-assisted.** **onesparecycle** brings 25 years of software engineering experience to WarpU. **Astra 6.3** helped with design, code, tests and documentation. Please send WarpU bugs to this fork.

When a test passes here, we can tell you which code ran and on what machine. For a claim about how the game feels, the GamePad gets the last word.

## Controls and settings

On Home, **+** opens Stream, Tuning and Controls. Switch pages with L/R. **A** applies a change for this run, **+** saves and **B** cancels. **Y** edits the current address. To add a computer while keeping the old profile, go to **↑ → Y**. On a flat profile, **ZR** tries Steam. A Steam profile needs a private IPv4 address and its own pairing file.

![IPv4 wheels on a simulated LAN](docs/ip-wheels.png)

The [commented example](warpu.conf) explains the parser, ranges and defaults. Flat files share settings across addresses. Sectioned files allow different apps and presets. Saving groups comments at the top and drops unknown entries. Keep a backup of hand-edited files. The preceding save is retained as `warpu.conf.bak`. Local artwork belongs in `artwork/<numeric-app-id>.png` under the app directory. Square PNGs up to 1024 × 1024 work best.

[Quick controls](docs/quick.md) · [System UI](docs/system-ui.md) · [Standalone sample](samples/ip_editor/README.md) · [Plan through 1.0](docs/ROADMAP-1.0.md) · [Donor review](docs/donor-register.md)

## Two media experiments introduced in RC3.5

The standard setup still uses SDL and the original decoded-frame queue. Try [native stereo on AX](docs/audio-ax.md) with `audio_ax = true`. For a separate trial, restore SDL and set `display_age_ms = 20` with `latest_frame = false`. WarpU can then skip an old decoded surface if a newer one is ready. Set the age back to zero to disable expiry.

## Measurements

Detailed overlay and per-frame SD logging are enabled by default for this test build. Log files live in `sd:/wiiu/apps/warpu/logs/`. Copy the matching summary, events and frames CSVs to a computer and run the inspector with Python 3.8 or newer.

```sh
python3 tools/inspect_logs.py /path/to/logs --seconds 60 --html report.html
```

See [telemetry fields](docs/telemetry.md), [hardware test plan and upstream review](docs/hardware.md) and [original upstream notes](docs/upstream.md). Screenshots are host renders with DejaVu Sans and synthetic computers. The console uses its system font.

## Build and verify

The source includes the pinned common library and ENet. No submodule download is required. The tested toolchain is devkitPPC r45, GCC 13.2.0 and WUT from the upstream builder image. The digest below specifies the Linux x86-64 image used for this build. Apple Silicon Docker users need amd64 emulation.

```sh
docker run --rm --platform linux/amd64 -v "$PWD:/project" -w /project \
  garyodernichts/moonlightbuilder@sha256:ea2e20e7316bc11305cfbf53c1650489204b4280ed0f0ae528ac1c22b4278b9b \
  sh -c 'make clean && make -j4 dist'
python3 tools/verify_wuhb.py warpu.wuhb --rpx warpu.rpx
```

On a devkitPro machine use `make clean && make -j4 dist`. The output contains the WUHB and an example config. Use `make dist-hbl` to stage the RPX card separately or `make sd-zips` for both [verified kits](docs/launchers.md#rebuild) from a clean Git checkout. For host checks run `bash tests/rc.sh` with the dependencies in the [candidate guide](docs/candidates.md). This suite uses local fixtures and a loopback peer.

Run `sh tools/export-system-ui.sh` or `sh tools/export-bonjour.sh` in the Git checkout to extract the controls or the [Bonjour kit](docs/bonjour-kit.md) with their own tests.

## License

WarpU is free software distributed under the [GNU GPL v3](LICENSE). New WarpU code uses GPL-3.0-or-later where indicated. Individual components retain their original licenses. See [credits](CREDITS.md) and [third-party notices](notices/README.md). WarpU is independent homebrew. The project is unaffiliated with Nintendo and Valve.
