# Sunshine on Apple Silicon · M1 and M5

Start with **Desktop, a wired Mac and a controller paired directly to the Mac**. That gives you a working way to play while you test the picture and sound. Then choose an input route for the GamePad. The main difference between Mac installations is the Sunshine build and its input support.

## 1. Identify your build

This guide uses [Sunshine v2026.914.233613](https://github.com/SunshineStream/Sunshine/releases/tag/v2026.914.233613) as its stable reference. Check the version in the startup log before following instructions for another release.

| Build | What to expect on Mac |
| --- | --- |
| [v2026.914.233613](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2getting__started.html) | The [requirements](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/) list macOS 14.2 or newer. The Mac guide describes native system audio and marks virtual gamepads unsupported. |
| [Development branch](https://docs.lizardbyte.dev/projects/sunshine/master/md_docs_2getting__started.html) | The prebuilt DMG currently targets Apple Silicon on macOS 15 or newer. The install section describes a separately licensed Virtual HID Broker. The same page still carries an older gamepad warning. Verify the backend and a real button press before relying on it. |
| [Older v2026.214.224301](https://docs.lizardbyte.dev/projects/sunshine/v2026.214.224301/md_docs_2getting__started.html) | The guide calls for audio loopback and lists no Mac gamepad support. An existing loopback setup may still be useful when testing an older installation. |

## 2. Install and authorize

1. Download **Sunshine-macOS-arm64.dmg** from your chosen release. Drag Sunshine into Applications, eject the disk image and launch the installed copy from a logged-in desktop. Run only one instance. If you previously used Homebrew, check for a running service before opening the app.
2. Connect the Mac and the Wii U Ethernet adapter to the same trusted LAN. Allow Sunshine to accept incoming connections on the Mac. Leave the firewall enabled. This setup needs no router port forwarding.
3. In **System Settings → Privacy & Security**, review the following permissions for the running copy of Sunshine. Choose **Quit & Reopen** when macOS offers it.
4. On the Mac itself open [Sunshine's local administration page](https://localhost:47990). Verify the local address before accepting its initial self-signed certificate. Set a unique login. In Applications confirm **Desktop** is present.

| Permission | Why and when |
| --- | --- |
| [Screen & System Audio Recording](https://support.apple.com/guide/mac-help/mchld6aa7d23/mac) | Allow screen capture and system audio. An audio prompt can appear when the first stream starts. |
| [Local Network](https://support.apple.com/guide/mac-help/mchla4f49138/mac) | On macOS 15 and later, allow access when Sunshine advertises itself on the LAN. |
| [Accessibility](https://support.apple.com/guide/mac-help/mh43185/mac) | Allow Sunshine if you want it to inject mouse or keyboard events. This permission alone cannot create a virtual gamepad. |
| Microphone | The stable build requests it for a specifically configured audio input such as a loopback device. Start with the system audio path below. |

## 3. Set the display, encoder and sound

- Use an awake, unlocked **16:9 SDR display at a fixed 60 Hz** where available. Start at 1920 × 1080 or 1280 × 720. On a headless Mac mini, first establish a working session with a display attached. On a laptop, leave the lid open for this test. If the image stretches, try a 16:9 external display or a 16:9 game window and inspect a circle and the four corners.
- Leave **Output Name** empty for the main display. To select a different one, use the numeric ID shown in Sunshine's detected-display log. Recheck it after changing a dock or monitor. The [Mac capture code](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/platform/macos/display.mm#L238-L277) shows how the display is selected and the requested stream dimensions are applied.
- Start with encoder selection on Auto. During a stream, look for **h264_videotoolbox** in the active encoder log. If needed, use the [Mac profile](profiles/macos.conf) to request VideoToolbox, real-time encoding and hardware operation. Save and apply in the web UI. For file edits, quit Sunshine first, back up the active configuration privately and merge only the relevant keys. Default locations are [~/.config/sunshine/](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/platform/macos/misc.mm#L105-L113) with [sunshine.conf and sunshine.log](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/config.cpp#L883-L888). Restart and check which encoder actually started.
- Keep **Audio Sink** blank for the native system tap. The [stable audio implementation](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/platform/macos/microphone.mm#L103-L133) selects that path when the setting is empty. Play an ordinary stereo recording with distinct left and right sounds. If you need a loopback device, route the Mac's audio to that device and enter its exact input name, such as `BlackHole 2ch`. Check the recording permission and reconnect. Clear the field and restore the original sound output to return to the native path.

**M1**. If the game itself misses 60 FPS, lower its rendering resolution to 720p and check the Mac's own display again. Keep the stream unchanged.

**M5**. If a high-refresh or variable-refresh screen shows uneven motion on the GamePad, compare a fixed 60 Hz output and a 60 FPS game limit. Test the changes separately. More GPU headroom gives no guarantee about the Wii U decoder or the wireless hop to the handheld.

Use the same [VideoToolbox settings](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2configuration.html) on both chips. Avoid custom one-reference-frame H.264 overrides. [Sunshine deliberately omits one](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/video.cpp#L1422-L1444) after observing all-keyframe output and excessive bandwidth on Apple Silicon.

## 4. Find, pair and test

On WarpU, press **Up → X** on Home to refresh Computers. Check the address against the Mac's Ethernet details. Select the Mac, press **A**, then use **A** to pair when prompted. Enter the displayed PIN in Sunshine on the Mac. On WarpU press **X**, choose **Desktop** and save with **Minus**. Press **Plus**, then **R** for Tuning. Select **Input route → View only** for the first playback test. Use **A** to apply and **A** on Home to play.

If discovery fails, run each check separately in Terminal on a Mac on the same LAN. A second Mac is useful because a host may see its own advertisement even when multicast cannot reach the Wii U. Stop each command with Control-C. Substitute the host's [actual local name](https://support.apple.com/guide/mac-help/mchlp2322/mac) for `studio.local`.

```sh
dns-sd -B _nvstream._tcp local.
dns-sd -G v4 studio.local
```

The first checks for a [published streaming service](https://github.com/SunshineStream/Sunshine/blob/v2026.914.233613/src/platform/macos/publish.cpp#L101-L118). The second asks for the Mac's IPv4 address. If the name resolves but the service is missing, try **Y → X** in Computers, type the name and use **R** for `.local`. If neither works, use the Ethernet IPv4 address manually. If that works, check local-network permission, guest isolation and which interface carries multicast. See [Computers](../docs/computers.md) for the picker's limits.

## 5. Choose the controller route

| Goal | Action and acceptance test |
| --- | --- |
| Ordinary Mac game on the stable reference | Keep WarpU on **View only** and use the controller attached to the Mac. Verify the game accepts input and that the GamePad still opens WarpU's quick menu. |
| GamePad input for a compatible emulator | Select **DSU** and start streaming. Configure the emulator on the same Mac to subscribe to the Wii U's LAN IPv4 address on UDP 26760, pad 0. First verify that this emulator build accepts full buttons and sticks over DSU. Some implementations use DSU only for motion. Test touch next and motion last. See [Switch setup](switch.md) and [relay checks](../docs/relay.md). |
| Virtual gamepad on a supported newer build | Follow that build's Mac instructions for the separately installed broker, Device Control and Data Access permission, and machine license. Check **Troubleshooting → Virtual Input** and enable a gamepad in **Configuration → Input**. Select **Direct** on WarpU and verify one button and both sticks in the game before testing extra features. |

For a repeatable trial, stream a moving scene at **854 × 480, 60 FPS, 3500 kbps, 1392-byte packets and stereo** for 75 seconds. Set those parameters in WarpU. Disconnect cleanly, reconnect twice and review [the final minute of telemetry](../docs/analysis.md). If a change causes a regression, restore the previous settings and repeat with the same game and input path. Keep the Mac build number, capture display, actual encoder and audio route with the result. Physical M1, M5 and Wii U performance remains to be measured.
