# Switch games on the Wii U GamePad with Lichii

**Run the game in Lichii on the Windows PC.** Sunshine streams that PC's picture and sound to WarpU. The Wii U sends buttons, sticks and touch back to Lichii on a separate controller channel called DSU. A physical Nintendo Switch has no role in this setup. WarpU cannot capture or control one directly.

This is the console relay proposed in [Lichii's Wii U plan](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/wiiu/README.md). WarpU implements that relay independently. The Wii U stays on and handles its normal wireless link to the GamePad. The donor's separate ESP32-C5 and Toffee setup, display manager, audio driver and background watcher are unnecessary here.

**Status** · The client has host-side tests for packets, control mapping, input isolation and reconnects. A complete run with Windows, Lichii and a physical Wii U is still pending. The PowerShell instructions below were checked against the pinned source. They apply to the Windows module. On macOS or Linux, first test ordinary Sunshine streaming. Emulator builds and their UDP input support need separate verification there.

## Two addresses, two jobs

Use a trusted private LAN. Replace both example addresses with your own. A DHCP reservation for the Wii U keeps the emulator's controller mapping stable.

| Device | Example | Where to enter it |
| --- | --- | --- |
| Windows 10 or 11 PC running Sunshine and Lichii | `192.168.1.40` | WarpU's host profile |
| Wii U with the official Ethernet adapter | `192.168.1.23` | Lichii's first DSU server, `192.168.1.23:26760` |

The PC initiates the DSU subscription. WarpU answers only the streaming host's private IPv4 address. A VPN or a second Ethernet or Wi-Fi interface can make the PC send from a different address. Keep both paths on the same interface. DSU has no authentication or encryption. Keep UDP 26760 off the internet.

## 1. Establish a working video stream

1. Launch Lichii on the PC at least once. Start a game you own locally, verify it works with sound, then close Lichii and `eden-cli.exe`. Locate both executables in the same folder.
2. Pair WarpU with Sunshine. Stream **Desktop** with **Direct** input. Confirm picture and stereo sound at 854 × 480, 60 FPS and 3500 kbps. Disconnect and end the Desktop session on the host before selecting a different app. WarpU resumes an existing session first.
3. Choose a Lichii build with the [DSU fixes](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/adr/0003-eingabe-ueber-dsu.md). Build 453 added stale-input release and 457 added touchscreen forwarding from pad 0 of the first server. The donor [reports using build 650](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/README.md#L189) with its own bridge. Record the exact build you test with WarpU.

## 2. Create a separate Windows profile

Use the [pinned donor source](https://github.com/Mendeln00/lichii-wiiu-gamepad/tree/fe49e11d44b8d601adf509ff4d342597b1781926) if you want its PowerShell helpers. From the extracted project's root, review the [settings writer](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/host/LichiiGamepad/Public/Set-LichiiGamepadLichiiConfig.ps1) and [input mapper](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/host/LichiiGamepad/Public/Set-LichiiGamepadInputProfile.ps1). Use Windows PowerShell 5.1 or later under the same Windows account that runs the game.

The following first-run procedure reads the usual `qt-config.ini`, creates a separate `warpu.ini` and installs a named controller profile in Lichii's input folder. It stops if either destination already exists. Preserve existing profiles before making changes. The two configurations can still share saves, users and shader caches.

```powershell
& {
    $ErrorActionPreference = 'Stop'
    $cfg = Join-Path $env:LOCALAPPDATA 'LichiiGamepad\warpu.ini'
    $pad = Join-Path $env:APPDATA 'lichii\config\input\WarpU.ini'
    $dsu = '192.168.1.23:26760'
    if ((Test-Path -LiteralPath $cfg) -or (Test-Path -LiteralPath $pad)) {
        throw 'Existing WarpU files found. Review and back them up before changing them.'
    }
    Import-Module .\host\LichiiGamepad\LichiiGamepad.psd1
    Set-LichiiGamepadLichiiConfig -LichiiConfigPath $cfg -DsuServer $dsu -TouchDevice 'min_x:0,min_y:0,max_x:853,max_y:479'
    Set-LichiiGamepadInputProfile -LichiiConfigPath $cfg -DsuServer $dsu -ProfileName 'WarpU'
    Get-Item -LiteralPath $cfg, $pad
}
```

The module's defaults target Toffee at `127.0.0.1:26760` with a 1919 × 941 maximum touch coordinate. Those defaults would send requests to the PC itself and misplace taps. Keep both overrides. The module sets Player 1 to **Handheld** in undocked mode. Lichii stores that controller under `player_8_` even though the DSU device is **pad 0**.

### Manual alternative on Windows

If your Windows setup blocks the module, leave the original settings alone. Use an isolated Lichii configuration for the trial. A working standalone controller profile requires the button and axis bindings as well as the UDP address. Use the emulator's controller UI where available to select the first UDP controller for Player 1, set Handheld and turn docked mode off. Start the stream first if the UI needs a live controller. Refer to the [button table](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/input-mapping.md).

For an existing, separately mapped CLI configuration, check these values with the emulator closed. Merge keys into the matching sections. Keep the existing bindings. This fragment alone does not map buttons.

```ini
[Controls]
enable_udp_controller\default=false
enable_udp_controller=true
udp_input_servers\default=false
udp_input_servers=192.168.1.23:26760
touch_device\default=false
touch_device="min_x:0,min_y:0,max_x:853,max_y:479"
player_0_type\default=false
player_0_type=4
player_0_connected\default=false
player_0_connected=false
player_8_type\default=false
player_8_type=4
player_8_connected\default=false
player_8_connected=true

[System]
use_docked_mode\default=false
use_docked_mode=0
```

If your build lacks a way to isolate the mappings, test Sunshine **Desktop** with WarpU **Direct** and a PC controller or an existing virtual controller profile. That checks the stream while leaving DSU touch and motion for a later trial.

## 3. Add the game to Sunshine

Use [apps/lichii.json](apps/lichii.json) as a template for an individual Sunshine application named **Switch - Lichii**. Preserve your existing application list. Use the executable's folder as the working directory. Supply full paths for the executable, the separate configuration and your local game. The [CLI design](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/adr/0007-eden-cli-mit-eigener-konfiguration.md) isolates the GamePad settings from the desktop UI.

The JSON is a one-app example. In the web UI, add a new application, enter the name and working directory and paste the following command after replacing all three paths. Use the plain text here for the UI. The backslashes and quotes in the JSON file are escaped for JSON only. If editing a backed-up apps.json with Sunshine stopped, merge just the object inside the apps array. Retain the original env and all other entries.

```text
"C:\Games\Lichii\eden-cli.exe" --config "C:\Users\YOUR_USER\AppData\Local\LichiiGamepad\warpu.ini" -f -g "D:\Games\Example\game.nro"
```

First verify the paths in PowerShell. Use your own filenames and the account that will launch the game.

```powershell
$cfg = Join-Path $env:LOCALAPPDATA 'LichiiGamepad\warpu.ini'
$exe = 'C:\Games\Lichii\eden-cli.exe'
$game = 'D:\Games\Example\game.nro'
Get-Item -LiteralPath $exe, $cfg, $game -ErrorAction Stop
& $exe --config $cfg -f -g $game
```

Confirm the game opens on Sunshine's captured display, then close it normally. In Sunshine use the real, expanded paths. PowerShell variables such as `$cfg` have no meaning in the Sunshine command box.

## 4. Enable the relay in WarpU

Use [client/warpu-switch.conf](client/warpu-switch.conf) as a reference. Back up `sd:/wiiu/apps/warpu/warpu.conf` and keep any working Desktop profile. A distinct named profile can target the same PC and use **Switch - Lichii** as the exact Sunshine app title. Use L/R on Home to change profiles.

On Home press **+**, then **R** for Tuning. Select **Input route → DSU**, press **A** to try it, or **+** to save. Keep `viewonly = false`, `disable_gamepad = false`, `remote = no` and `dsu_motion = false` for the first run. Start **Switch - Lichii**. While streaming, DSU replaces the normal Moonlight controller, mouse and touch routes. Use the PC keyboard if a Windows dialog needs attention.

## 5. Verify the return path

| Symptom | Check |
| --- | --- |
| Video works but buttons do nothing | The emulator must subscribe to the Wii U while WarpU is streaming. Verify `dsu_open`, `dsu_subscribed` and a positive `dsu_reports` count in the event log after a normal disconnect. A report count alone cannot prove reception. |
| Buttons work but touch misses | Make the Wii U the first DSU server. Verify pad 0, Handheld mode and the inclusive bounds 0–853 and 0–479. Tap all four corners, drag, lift and tap again. |
| A second controller appears | Check the selected profile, the DSU route and any other virtual controller software. One GamePad supplies both sticks and one touch contact. |
| Reconnect fails | Close other DSU viewers. WarpU leases one receiving port for five seconds after renewal. Wait for expiry and reconnect. If the Wii U's address changed, update both the server entry and controller mapping. |
| The pointer moves on the desktop | Verify the active profile actually uses DSU. Ordinary Direct input can drive the PC mouse. |
| Gyro feels too strong or reversed | Disable motion. Check axes, signs, gain and drift before trying a game that needs aiming. |

Test the Nintendo face buttons by position. WarpU's A/B swap belongs to Direct input. This relay has no separate Switch Capture button or DSU rumble feedback. Hold **L + R + Minus** for 750 ms to disconnect. End the host app separately if you want to switch games.

Only then try **DSU + motion**. The [WarpU mapper](../src/wiiu/dsu_pad.c) assumes turns per second and multiplies by 360. The [reviewed Lichii receiver](https://github.com/zortos293/Lichii/blob/fdc7cdaf/src/input_common/drivers/udp_client.cpp#L254-L267) applies a 1/312 gyro gain and rearranges axes. Measure a physical 90-degree turn around each axis before adjusting sensitivity. See the [sensor test](../tests/dsu_pad/README.md) and [relay diagnostics](../docs/relay.md).
