# Mac host with GamePad controls and system sound

**Use Sunshine with Virtual HID Broker on an Apple silicon Mac running macOS 15 or newer.** On the Wii U choose **Direct**. A game on the Mac should see an Xbox Series controller when the stream starts. The GamePad should play the Mac's stereo mix. No second controller, microphone or loopback driver is needed for this path.

Both packages below are **pre-releases**. The broker requires a separate license. The [LizardByte store](https://app.lizardbyte.dev/store/) lists a trial with its annual plan and a lifetime option. Check the current terms before signing up. The trial is a good time to test the actual game you want to play.

## 1. Get the two matching downloads

| Download | What it provides |
| --- | --- |
| [Sunshine v2026.1222.2918](https://github.com/SunshineStream/Sunshine/releases/tag/v2026.1222.2918) · [Apple silicon DMG](https://github.com/SunshineStream/Sunshine/releases/download/v2026.1222.2918/Sunshine-macOS-arm64.dmg) | Screen capture, hardware H.264, stereo system audio and the Moonlight controller receiver |
| [libvirtualhid v2026.1221.331.14](https://github.com/LizardByte/libvirtualhid/releases/tag/v2026.1221.331.14) · [universal DMG](https://github.com/LizardByte/libvirtualhid/releases/download/v2026.1221.331.14/libvirtualhid-macOS-universal.dmg) | The signed Virtual HID Broker service and Virtual HID Control test app |

The Mac release matters. September's [Sunshine v2026.914.233613](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2getting__started.html) supports native audio but predates [Mac gamepad support](https://github.com/SunshineStream/Sunshine/pull/5807). A stale warning about controllers remains in the December setup page. The [December input code](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/src/platform/macos/input.cpp) checks the broker and machine license. Its [dependency lock](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/package-lock.cmake#L71-L78) selects the exact libvirtualhid revision above. Use the tagged downloads even if a generic download button offers an older stable version.

**Evidence.** The [upstream Xbox tests](https://github.com/LizardByte/libvirtualhid/pull/208) exercised both Xbox One and Series through Apple's GameController framework and Steam with a signed broker. The [maintainer repeated the GameController checks](https://github.com/LizardByte/libvirtualhid/pull/208#pullrequestreview-5676468163). This verifies a key part of the controller path. WarpU still needs an end-to-end session on a real Wii U with each Mac.

### Check the downloads

For the two exact files above, run these commands in Terminal and compare the results with the GitHub release digests below. If a hash differs, stop and check the version before installing anything.

```sh
cd ~/Downloads
shasum -a 256 Sunshine-macOS-arm64.dmg libvirtualhid-macOS-universal.dmg
```

```text
c8dd1d1f73ebad39ad31e68482a2e240ff76cc304b891d6257f266834bf33934  Sunshine-macOS-arm64.dmg
b30753063abf695684f78ba4905037285a1e73f7dcc5167f57d84faa81d02aea  libvirtualhid-macOS-universal.dmg
```

## 2. Install the host and the gamepad service

1. **Prepare the Mac.** Connect the Mac and Wii U by Ethernet to the same trusted private network. Keep the firewall on and UPnP off. No router port forwarding is required. Stop any previous Sunshine app or Homebrew service. Back up the [configuration directory](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/src/platform/macos/misc.mm#L349-L356) at `~/.config/sunshine/` privately. It can contain keys and pairings.
2. **Install Sunshine.** Open the arm64 disk image, drag Sunshine to Applications and eject it. Launch the installed copy from a logged-in desktop. On the Mac open [the local web UI](https://localhost:47990). Verify the local address before accepting its initial self-signed certificate. Set a unique login. Keep **Desktop** under Applications.
3. **Allow screen, sound and LAN access.** In System Settings → Privacy & Security, allow Sunshine under [Screen & System Audio Recording](https://support.apple.com/guide/mac-help/mchld6aa7d23/mac) and [Local Network](https://support.apple.com/guide/mac-help/mchla4f49138/mac). Audio permission may appear on first playback. Choose Quit & Reopen if offered. Allow [Accessibility](https://support.apple.com/guide/mac-help/mh43185/mac) for Sunshine if using mouse or keyboard forwarding.
4. **Install the broker separately.** Open the universal disk image. Review and run **Install libvirtualhid.command** from that signed package. It requests administrator authorization to install the service and test app. Keep macOS security protections enabled.
5. **Authorize the broker.** In Privacy & Security → **Device Control and Data Access** (called **Accessibility** on older versions), add and enable `/Applications/VirtualHIDBroker.app`. This is a broad permission. Check the app and publisher first. The service cannot show its own permission prompt. After changing access, restart the Mac or restart just the service with the following [upstream command](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/docs/getting_started.md#L460-L483).

```sh
sudo launchctl kickstart -k system/dev.lizardbyte.app.libvirtualhid
```

6. **Activate once on this Mac.** Use Applications → Virtual HID Control → License or Sunshine → Troubleshooting → Virtual HID Broker License. Keep the key out of configuration files and logs. A yearly license needs online validation when the service restarts. See [installation and offline behavior](https://github.com/LizardByte/libvirtualhid/blob/v2026.1221.331.14/docs/macos-gamepad.md).
7. **Test locally.** In Virtual HID Control create a single Xbox Series test device. Check that the intended game or Steam → Settings → Controller sees and responds to a test button and stick. Remove the test controller and close the test app. A leftover test device can take player one. Then check Sunshine → Troubleshooting → Virtual Input for broker and license status.

## 3. Capture the game and everything you hear

- **Display.** Keep an awake, unlocked 16:9 SDR display at 60 Hz. Start at 1920 × 1080 or 1280 × 720. On a headless Mac mini, connect a real display for this first trial. On a notebook, leave the lid open. Keep Output Name blank for the main screen. If another display is captured, use its numeric ID from Sunshine's startup log and recheck after changing docks.
- **Video.** Start on Auto or apply the [Mac settings fragment](profiles/macos.conf). The [native VideoToolbox encoder](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/src/platform/macos/vt_encoder.mm#L670-L693) requires hardware acceleration. Look for `h264_vt` or `VideoToolbox session uses` in the active stream log. A startup probe by itself proves little. M1 and M5 use the same profile. If the game misses 60 FPS locally, reduce its rendering resolution first. For high-refresh panels, compare a fixed 60 Hz mode and a 60 FPS game limit separately.
- **Audio.** In Configuration → Audio/Video, enable audio streaming and **clear Audio Sink completely**. Save and apply. The [empty field selects the system tap](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/src/platform/macos/microphone.mm#L104-L138). A named device selects an audio input and may ask for microphone permission. Leave the normal output device selected in macOS. In Sunshine's session log expect `Using macOS system audio tap for capture.`
- **Where sound plays.** The [global stereo tap](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/src/platform/macos/av_audio.mm#L653-L685) can pick up other apps and notification sounds too. Close private audio sources before sharing. Leave WarpU's **Play audio on host** off for listening at the Wii U. To hear both the Mac speakers and GamePad, choose **Plus → R → R → Play audio on host → On** in WarpU or set `localaudio = true` in `warpu.conf`. Reconnect after changing it. Two nearby speakers can make a short delay sound like an echo.
- **Controls.** In Sunshine → Configuration → Input enable gamepad input, choose Virtual HID Broker and select Xbox Series. Save, apply and reconnect. If a game only supports another profile, try DualSense next and restart the game. The [configuration reference](https://github.com/SunshineStream/Sunshine/blob/v2026.1222.2918/docs/configuration.md#gamepad_driver) lists the supported settings.

To edit files instead of using the UI, quit Sunshine and merge the fragment into the active `sunshine.conf`. Remove a previous `audio_sink` entry, retain your unrelated settings and applications, then restart. The equivalent controller and sound settings are below. They belong on the Mac.

```ini
controller = enabled
gamepad_driver = virtualhid
gamepad = xseries
stream_audio = enabled
```

## 4. Pair and prove both paths on the Wii U

1. On WarpU Home press **Up**, then **X** to refresh Computers. Match the displayed IPv4 address to Ethernet in Mac network settings. Select the Mac, press **A**, then **A** to pair when prompted. Enter the PIN on that Mac in Sunshine. Press **X** on Home and choose **Desktop**. Start with the [wired client settings](client/warpu-wired.conf).
2. On Home press **Plus → R → Input route → Direct**. Use **Plus** to save. Leave `viewonly`, `dsu` and `disable_gamepad` false. Request **854 × 480, 60 FPS, 3500 kbps, 1392-byte packets and stereo**. Press **A** on Home to stream.
3. **Check the mix.** Open [check-mac.html](check-mac.html) in a browser on the Mac during the Desktop stream. Select **Play stereo test**. Listen for the left tone followed by the right tone. Press a button while the page is in focus to check the virtual controller. Some browsers expose only a subset of controllers. Verify again in Steam or the game. Play a left/right stereo test on the Mac, then mix a game sound with another ordinary audio source. Listen on the GamePad. Pause each source independently. Both should be audible in the right channel positions, with no microphone pickup.
4. **Check real game input.** Leave all other controllers disconnected. With the stream running, open Steam → Settings → Controller → Test Device Inputs, or the game's own control screen. Test one press and release of every face button, both sticks and their clicks, D-pad and shoulders. Verify the player stops when you release the stick. Repeat inside the game. Use WarpU's **Swap A/B and X/Y** only if you prefer the other layout.
5. **Check reconnects.** Press and release **L + R + Plus**, disconnect, then reconnect twice. Verify one controller, working stereo and no stuck inputs each time. Run the [75-second moving-scene test](verification.md) and review [the final minute of logs](../docs/analysis.md). Record the macOS and package versions, game, display mode, input profile, active encoder and audio route. Measure on M1 and M5 independently.

## 5. Find the failing link

| Symptom | First action |
| --- | --- |
| Mac missing from Computers | Try the Mac's wired IPv4 address with Y. If the address works, check Local Network access, guest isolation and Bonjour using [Computers](../docs/computers.md). |
| Black screen after replacing Sunshine | Verify permissions for the running copy in Applications, then quit and reopen it. Try one active SDR display. |
| Picture with silence or microphone sound | Clear the Audio Sink, enable audio streaming, check the audio recording permission and reconnect. Check the tap log and WarpU's local volume. |
| No controller in Virtual HID Control | `license_required` points to activation, `backend_unavailable` to the service, and `backend_failure` to broker permissions. Check license status with `/usr/local/bin/libvirtualhid-license status`. |
| Test device works, streaming pad absent | Remove the local test device. Verify Sunshine's actual version, gamepad backend and input switch. Check Direct on WarpU, then open a fresh Desktop stream before starting the game. |
| Game sees a controller but buttons do nothing | Verify both December packages. Compare Xbox Series and DualSense, reconnecting after each change. Check the game's controller mappings and Steam Input independently. |
| Two players or double input | Close the test app and extra mapping utilities. Disconnect local pads, restart the game and verify one virtual device. |

To isolate DNS on the LAN, run each command on a Mac. Stop with Control-C and replace the example with the host's [actual local name](https://support.apple.com/guide/mac-help/mchlp2322/mac).

```sh
dns-sd -B _nvstream._tcp local.
dns-sd -G v4 studio.local
```

## 6. Alternatives and rollback

**No broker license for a compatible emulator.** An emulator with full DSU input support can subscribe directly to WarpU at the Wii U's private IPv4 address, UDP 26760, pad 0. Use the DSU route only for such an emulator. This does not create a system-wide macOS gamepad. Some emulators only consume motion. The [Lichii walkthrough](switch.md) targets Windows. See [relay checks](../docs/relay.md) for the packet and touch tests.

**Community route for noncommercial testing.** The [OpenJoystickDriver fork](https://github.com/srikanthamsa/sunshine-macos-gamepads/tree/99df5220ad9defc92b0243d2e879304379a80fd8) documents successful Moonlight input on an Apple silicon Mac. At review time the fork has no prebuilt GitHub release. It requires a source build and a separate [OpenJoystickDriver](https://gitlab.com/xte/openjoystickdriver/OpenJoystickDriver) installation. Check the driver's license and compatible API version before proceeding. The fork uses a local socket and access token. Keep that token private. [Issue 13](https://github.com/srikanthamsa/sunshine-macos-gamepads/issues/13) reports a controller visible to Steam but missing in native GameController games. [Issue 18](https://github.com/srikanthamsa/sunshine-macos-gamepads/issues/18) covers the driver move and SDK update. Check your game before relying on this route.

**Roll back.** Save and exit the game. End the stream, quit Sunshine and restore the previous app and private settings backup. Use Virtual HID Control → License → Deactivate this machine if retiring the broker. Restore the original display and audio settings. For a video-only diagnostic, choose View only in WarpU and use a controller physically attached to the Mac.
