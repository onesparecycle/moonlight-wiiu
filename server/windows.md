# Sunshine on Windows for WarpU

Start with **Windows 11 x64, the Sunshine installer, an active SDR display at 60 Hz and wired Ethernet**. Use Direct input and the Desktop app first. On WarpU request 854 × 480 at 60 FPS, 3500 kbps, 1392-byte packets and stereo. Once that path works, change one setting per run. These are starting points for a console trial. We have no measured Windows-to-GamePad latency to quote.

## 1. Choose a release

| Host | Recommended path |
| --- | --- |
| Windows 11 x64 | This guide targets [Sunshine v2026.914.233613](https://github.com/SunshineStream/Sunshine/releases/tag/v2026.914.233613). Its [system requirements](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/) list Windows 11 or later. Use a GPU with a working H.264 hardware encoder. |
| Windows 10 | Treat an existing installation as a legacy compatibility test. Record the exact Sunshine release before changing it. The [v2025.924.154138 requirements](https://docs.lizardbyte.dev/projects/sunshine/v2025.924.154138/index.html) explicitly included Windows 10. Its [configuration reference](https://docs.lizardbyte.dev/projects/sunshine/v2025.924.154138/md_docs_2configuration.html) documents the encoder knobs below. Keep the system supported and patched. Prefer a supported Windows 11 host for a new build. |
| Windows on Arm | The pinned release describes its ARM64 build as experimental and warns that hardware acceleration is unavailable. This guide and the three GPU fragments target x64 machines. |

Check the tag on the [release page](https://github.com/SunshineStream/Sunshine/releases/latest) against the About or log version on your PC. The [development guide](https://docs.lizardbyte.dev/projects/sunshine/master/md_docs_2getting__started.html) describes a unified EXE installer and Virtual HID Broker. The pinned Windows release uses an architecture-specific MSI and calls the optional product Virtual HID Driver. Follow the instructions for the installed version.

## 2. Install and protect the host

1. Install the GPU vendor's driver and restart if requested. On a desktop, connect the active monitor to the GPU you intend to capture. On a laptop, plug in power and keep the screen awake throughout the first test.
2. On the pinned Windows 11 release, choose **Sunshine-Windows-AMD64-installer.msi** for either an Intel or AMD x64 CPU. The installer configures a Windows service. Run one instance. If changing installer type, first back up the existing configuration privately and follow the [installer migration instructions](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2getting__started.html).
3. In Windows Security → Firewall & network protection, verify the Sunshine app rule for your trusted private network. Keep the firewall enabled. Avoid public-network exceptions and router port forwarding. Leave UPnP off. See [Microsoft's firewall guidance](https://support.microsoft.com/en-gb/windows/security/firewall/risks-of-allowing-apps-through-windows-firewall).
4. On that same PC, open [Sunshine locally](https://localhost:47990). A fresh install uses a self-signed certificate. Verify you are visiting your own localhost address before proceeding. Create unique admin credentials. If you only administer Sunshine on this PC, set `origin_web_ui_allowed = pc`. Leave the streaming base port at `47989`. The console uses the computer's address without a port.
5. Keep a private backup of the installation's configuration directory, normally `%ProgramFiles%\Sunshine\config`. It can contain credentials and pairing state. Retain the existing `apps.json`. Use the web UI to apply selected settings from one profile. If editing `sunshine.conf` directly, end streams, stop the Sunshine service via `services.msc`, change only the relevant keys once, then start the service again. Restore the backup if a change prevents startup.

## 3. Capture the right display

1. Open Settings → System → Display. Select the actual game display, turn off HDR for this test and select a supported 16:9 mode such as 1280 × 720 or 1920 × 1080. Under [Advanced display](https://support.microsoft.com/en-gb/windows/hardware/display-graphics/change-the-refresh-rate-on-your-monitor-in-windows), choose 60 Hz if available. Record the actual rate, including 59.94 Hz if that is what the panel offers. Cap a test game at 60 FPS and leave enough GPU headroom for capture.
2. Leave Sunshine's automatic display reconfiguration disabled for the baseline. WarpU requests a separate 854 × 480 video stream. The monitor can stay at its normal supported resolution. Pick Desktop Duplication (`capture = ddx`). The pinned build's alternative Windows Graphics Capture mode is beta and incompatible with the service.
3. Start with `adapter_name` and `output_name` unset. If the wrong screen appears, open Sunshine's startup log and locate the matching active display by its friendly name, resolution and refresh rate. Copy that entry's full `device_id`, including braces, to `output_name`. A monitor's number in Windows Settings cannot substitute for this ID.
4. For multiple GPUs, use the bundled tools from PowerShell. These commands only list local devices.

```powershell
& "$env:ProgramFiles\Sunshine\tools\dxgi-info.exe"
& "$env:ProgramFiles\Sunshine\tools\audio-info.exe"
```

If necessary, copy the exact adapter description into `adapter_name` and reconnect. Desktop Duplication captures from the GPU driving the display. On hybrid laptops, the GPU rendering a game may differ from the GPU driving its panel. DXGI enumeration alone can be misleading. Verify the selected display **and** the actual session encoder in the Sunshine log. If a forced encoder fails, remove the override, let Sunshine select automatically and check which hardware path works. A software fallback changes the test.

## 4. Pick one hardware encoder

The [versioned encoder reference](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2configuration.html) explains the settings. The following comparisons assume H.264 SDR and the same scene, game settings, display rate and client bitrate each time.

| GPU and example | First run | If pacing or quality is poor |
| --- | --- | --- |
| [NVIDIA NVENC](profiles/windows-nvidia.conf) | `encoder = nvenc`, P1, quarter-resolution two-pass and zero VBV increase. Two-pass helps control large frame bursts. | For visible compression on a stable connection, try a modest client bitrate increase first. If an encoder freeze occurs only with HAGS enabled and VRAM near full, reduce game memory use. Test `nvenc_realtime_hags = disabled` separately. |
| [AMD AMF](profiles/windows-amd.conf) | `encoder = amdvce`, `amd_usage = ultralowlatency`, balanced quality, preanalysis off and `amd_rc = vbr_latency`. | If unusually large frames coincide with loss, change only `amd_rc` to `cbr`. Compare PEAK, unrecoverable frames, pacing and visible artifacts. Keep the better result. CBR still allows frame-size variation. |
| [Intel Quick Sync](profiles/windows-intel.conf) | `encoder = quicksync`, `qsv_preset = medium` and automatic H.264 entropy coding. The Intel GPU needs to be enabled and available to Windows. | If host encoding time rises with load, try `qsv_preset = fast` for one run and compare fine text in motion. If Quick Sync never initializes, check the Intel graphics driver and display arrangement first. |

A launch log can contain probes of several encoders. Confirm the encoder actually used **after** WarpU starts a session. The client requests H.264. Leave HEVC and AV1 availability alone for other clients.

## 5. Input and audio

**GamePad.** On Wii U choose Direct and leave `disable_gamepad`, `viewonly` and `dsu` false. In Sunshine → Configuration → Input enable controller forwarding. Use `gamepad = x360` for a straightforward test. On the pinned Windows 11 release, save a driver choice under Input.

- **All Available Drivers** prefers a licensed Virtual HID Driver and permits a compatible ViGEmBus fallback for Xbox 360 or DS4. The paid driver requires version `2026.914.1218.10` or later for this release. Check its status on the Troubleshooting page.
- **ViGEmBus** is a discontinued fallback. Sunshine documents version 1.17 or newer. An existing compatible installation can provide basic Xbox 360 emulation without a paid license. Older Sunshine versions have different controls. Follow their own [gamepad troubleshooting](https://docs.lizardbyte.dev/projects/sunshine/v2025.924.154138/md_docs_2troubleshooting.html) and omit the newer `gamepad_driver` key.

While streaming Desktop, press **Win + R** on the host, run `joy.cpl`, open the virtual controller's properties and test both sticks and each button. Expect one response per press. Temporarily close other remappers if an action fires twice. Check the game separately once the Windows test works. WarpU's `swap_buttons` changes the in-game face-button layout. For an emulator consuming GamePad touch and motion over [DSU](../docs/relay.md), the emulator instead subscribes to the Wii U. WarpU suppresses ordinary controller and pointer forwarding in that mode. To run a Switch game in Lichii, follow the [GamePad relay guide](switch.md). Sunshine's Switch Pro setting only selects a virtual controller type.

**Audio.** Start with Windows' default stereo playback device, Sunshine audio streaming enabled and `audio_sink` unset. Play a known left/right sample locally before pairing. If the game uses a different output, align the game's Windows mixer output with the captured endpoint or use the exact endpoint from `audio-info.exe`. Use a device ID when audio endpoint names collide. To mute the room while keeping the stream audible, test a working virtual playback device such as Steam Streaming Speakers in `virtual_sink`. WarpU's `localaudio = true` requests simultaneous playback on the PC. Check the selected audio device again after switching an HDMI monitor or headset.

## 6. Pair, verify and recover

1. Run `ipconfig` on the PC and find the wired adapter's IPv4 address. Match it against WarpU → Computers. Sunshine [registers its local service through Windows DNS APIs](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/platform/windows/publish.cpp). Look for a successful mDNS registration in the Sunshine startup log. An extra Bonjour installation is unnecessary for that registration.
2. If the PC is missing, press X to refresh. Then try Y and the wired IPv4 address. A working direct connection narrows the problem to discovery. Check guest-network isolation, multicast filtering and the selected interface. If both paths fail, check the service, active LAN, base port and private firewall profile. See [how the picker works](../docs/computers.md).
3. Select the host, press A and enter the displayed PIN in Sunshine → PIN on the PC. Choose Desktop on WarpU, save with Minus and connect. If Desktop works but a specific game fails, launch it manually on the PC. Check its path, working directory and service access before adjusting the encoder.
4. Stream continuous motion for 75 seconds using the [wired baseline](../docs/hardware.md). Check stereo, input, picture edges, game speed and reconnect twice. Review [WarpU's telemetry](../docs/telemetry.md) alongside the Sunshine session log. A rising decode queue on Wii U and a burst of unrecoverable network frames call for different tests. Keep the initial ping timeout and FEC defaults while isolating the first failure.
5. If controls or video fail after a change, return to Desktop, restore the last working configuration and reconnect. Consult [Sunshine troubleshooting for this release](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2troubleshooting.html). Keep the PC's credential files, private device identifiers, PIN and raw session logs out of public reports.
