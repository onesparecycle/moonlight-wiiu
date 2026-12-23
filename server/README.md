# Set up a WarpU streaming host

**Try WarpU Setup first.** Extract the matching Setup archive on the computer that runs the game. Open WarpU Setup.app on Apple silicon macOS 15+ or WarpU-Setup.exe on Windows x64. Keep the OS protections on. These test builds lack a publisher certificate. If launch is blocked, follow the manual instructions below.

The wizard opens in the local browser. Choose English or Russian. Review any installation or settings change, finish native permission prompts and click Check again. The Mac virtual controller needs a separate license. Windows 10 uses a legacy build. Pair in Sunshine and test on the last page. If a config is protected, export the settings and apply the shown values through Sunshine. Do not replace your entire configuration with a fragment.

On the console launch the WUHB from the Wii U Menu with Aroma. On Home or Computers tap Help or press the right stick. Try the local button test before diagnosing a host controller.

Start with **Sunshine → WarpU → GamePad**. Run the game on the computer. Put WarpU on an Aroma-equipped Wii U and keep the GamePad paired with the console. The official Ethernet adapter carries the stream to the Wii U. The last hop to the handheld still uses the console's radio.

| Goal | Start here | What you need |
| --- | --- | --- |
| Stream Windows games | [Windows 11 and existing Windows 10 hosts](windows.md) | Sunshine, an active display and working controller forwarding |
| Stream a Mac desktop or game | [Apple silicon M1 and M5](macos.md) | Sunshine and Virtual HID Broker, a machine license, macOS 15 or newer and system audio permission |
| Play a Switch title through Lichii | [Switch and DSU](switch.md) | A working emulator on the same Windows PC as Sunshine, a separate Handheld profile and the Wii U's address |
| Check 480p60 before playing | [Motion chart and trial comparison](trial.md) | A browser on the streaming computer and 75 seconds of continuous motion |
| Find a stall or reduce latency | [Measurement and recovery](verification.md) | A reproducible moving scene and WarpU's SD logs |

**Mac** · Install [the matched December builds](macos.md) of Sunshine and Virtual HID Broker. They provide a virtual Xbox Series controller and native system stereo. Both builds are pre-releases.

**Windows** · This guide uses [Sunshine v2026.914.233613](https://github.com/SunshineStream/Sunshine/releases/tag/v2026.914.233613) as a fixed reference. Match the [setup guide](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2getting__started.html) and [configuration reference](https://docs.lizardbyte.dev/projects/sunshine/v2026.914.233613/md_docs_2configuration.html) to the installed release. These starting points still need hardware trials.

## First working stream

1. **Wire both ends.** Put the computer and the official Wii U Ethernet adapter on the same trusted private network. Select the wired connection on Wii U. Leave the host awake and the desktop unlocked. Keep the GamePad close for this run. Disable automatic sleep temporarily and restore it afterwards.
2. **Choose the host display.** Start with a 16:9 SDR screen at 60 Hz. Keep 1280 × 720 or 1920 × 1080 on the host. WarpU requests 854 × 480 separately. Confirm the game itself can hold 60 FPS locally before diagnosing the network.
3. **Install one Sunshine instance.** Follow the OS chapter. On the streaming computer open [the local web UI](https://localhost:47990). Choose a unique login. Keep the standard base port 47989, UPnP off and the firewall on. No internet forwarding is needed. Retain the Desktop entry in Applications. Begin with encoder selection on Auto.
4. **Open WarpU.** Install the WUHB in `sd:/wiiu/apps/warpu/`. Preserve your existing configuration and pairing files. On a new installation open Computers. On an existing profile press Up. Press X to refresh. Check both name and IPv4 address before choosing a row and pressing A.
5. **Pair on the host.** If prompted, press A on the GamePad. Enter the displayed PIN in Sunshine on the intended computer. Back on WarpU, press X for apps, select Desktop, then Minus on Home to save. Keep autostream off during setup.
6. **Check video, sound and the controller.** On Windows and Mac choose Plus → R → Input route → Direct. Press A to apply, then A on Home to start. Move both sticks and release them. Play two sound sources at once. Check stereo on the GamePad and stop each source independently. On Windows, use the [Switch library](switch.md) for Lichii games after this test.
7. **Stop and reconnect twice.** Press and release L + R + Plus to open the local menu. Disconnect leaves the application open. When you need another app, save your work and end the previous one normally on the host. WarpU resumes an existing session first. A new selection cannot displace it.

If Computers is empty, press Y on that screen and enter the computer's Ethernet IPv4 address. To enter a name instead, press X in the address editor and R to append `.local`. An IP that works when a name fails points to local discovery or name resolution. Do not change the encoder to fix discovery.

## Which machine owns which file?

| File | Destination | What to do |
| --- | --- | --- |
| [NVIDIA](profiles/windows-nvidia.conf), [AMD](profiles/windows-amd.conf), [Intel](profiles/windows-intel.conf) or [Mac](profiles/macos.conf) | Sunshine on the computer | Pick one matching fragment. The Mac version also enables virtual controller and sound forwarding. |
| [Lichii application](apps/lichii.json) | Sunshine on the Windows PC | Add one app after adapting three absolute paths and its working directory. Keep Desktop. |
| [Wired profile](client/warpu-wired.conf) or [Desktop and Switch](client/warpu-switch.conf) | `sd:/wiiu/apps/warpu/warpu.conf` | Substitute the computer's address. Keep your existing unrelated profiles. |
| `warpu.ini` | Lichii on Windows | The DSU destination is the Wii U's IPv4 address and UDP 26760. See the Switch chapter. |

### Applying an encoder profile

Use the web UI when possible. Use only the settings for your installed build. On Mac leave Audio Sink blank. To edit a file, close the stream, stop Sunshine and make a private backup of its configuration directory. Find the active `sunshine.conf`. Replace the matching settings once each, keeping unrelated entries, then restart. Check the first real session log. If a forced encoder fails, restore the previous settings and return to Auto. Never paste the Wii U file into Sunshine.

Stay with H.264 SDR, stereo, 60 FPS, 3500 kbps and a packet size of 1392 on the **client**. The client already requests H.264. Leave the host's HEVC and AV1 settings available to other devices. Leave the host ping timeout at its reference default of 10000 ms and FEC at 20% for the comparison. A longer timeout can delay a disconnect. It cannot deliver missing video frames.

### Using the Switch library

One normal Windows Desktop profile is enough. Pair with Sunshine and press **Right** on Home. WarpU groups [Switch games](switch.md) and uses DSU for just that launch. Add more titles with the [local app list generator](lichii-apps.md).

### Optional two-profile shortcut

The example uses `192.168.1.40` for the PC and `192.168.1.23` for the Wii U. Replace both copies of the PC address in the Switch example. Put the console's address in Lichii. Use L/R on Home to select the named profiles individually. If you already have a sectioned file, copy just the host sections with unique IDs. Retain the existing general settings and explicitly check the DSU flags on both hosts. Back up your file before changing formats.

A service advertisement or a prior pairing hint can be stale. Use a private LAN and verify the host before approving a PIN. Keep pairing records, configuration backups, network identifiers, game paths and raw logs private.
