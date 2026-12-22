# Switch games on the Wii U GamePad with Lichii

**Run the game in Lichii on the Windows PC.** Sunshine streams that PC's picture and sound to WarpU. The Wii U sends buttons, sticks and touch back to Lichii on a separate controller channel called DSU. A physical Nintendo Switch has no role in this setup. WarpU cannot capture or control one directly.

This is the console relay proposed in [Lichii's Wii U plan](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/wiiu/README.md). WarpU implements that relay independently. The Wii U stays on and handles its normal wireless link to the GamePad. The donor's separate ESP32-C5 and Toffee setup, display manager, audio driver and background watcher are unnecessary here.

**Status** · The client has host-side tests for packets, control mapping, input isolation and reconnects. A complete run with Windows, Lichii and a physical Wii U is still pending. The PowerShell instructions below were checked against the pinned source. They apply to the Windows module. On macOS or Linux, first test ordinary Sunshine streaming. Emulator builds and their UDP input support need separate verification there.

## Quick checklist for an existing Lichii setup

- **On the PC**, make sure one game starts locally in Lichii. Create an isolated Handheld profile with the first DSU server pointing to the Wii U.
- **In Sunshine**, add one application named `Switch - Lichii` with that profile and the path to your game. Keep Desktop.
- **On Wii U**, connect to this PC and press **Right → A**. Check **L + R + Plus** for a DSU subscription. Use **B** to close the panel and test the controls.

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

## 4. Open the Switch library

**Keep the normal Desktop profile on the Wii U.** Use the [wired example](client/warpu-wired.conf) if you need one. Choose Direct and leave `viewonly`, `disable_gamepad` and `dsu` false. Set `remote = no` for this wired setup. A saved numeric address or a resolved `.local` name must lead to the streaming computer's private IPv4 address.

1. Save your work and end the previous Sunshine app. Reconnect in WarpU. From the paired Home screen press **Right** on the D-pad or tap **Switch**. The library lists only Sunshine applications starting with the exact prefix `Switch - `. The prefix is hidden on the tiles. The example **Switch - Lichii** appears as **Lichii**.
2. Check the DSU destination at the top. It is the Wii U's address. Copy it to Lichii's settings if needed. If the console cannot display an address, check the wired connection or DHCP reservation. An empty library shows setup instructions. Press **X** after adding a game.
3. Pick a tile with the D-pad or touch. **L/R** moves between pages of six. **Y** shows setup and **B** goes back. Press **A** or tap **Play** to start. WarpU checks the app ID, name, pairing and active session again. If another app is active, save and close it normally on the PC, disconnect and reconnect.
4. The launch temporarily uses DSU. WarpU does not send duplicate Moonlight gamepad, mouse or touch events. Use the PC keyboard for Windows dialogs. With a normal Direct profile, motion starts off. **Plus** in the library toggles experimental motion for this launch. It does not change `warpu.conf`.
5. Press and release **L + R + Plus** in the game. **Waiting for DSU** means the console has no current subscription. **DSU subscribed** means the host requested controller reports. Verify actual input in the game. The indicator can return to waiting after five seconds without renewal.
6. Choose **Disconnect** to leave the game running. To continue, reconnect, press **Right**, choose the **Running** tile and press **A** for **Resume**. Home's ordinary Resume uses your saved input route. To change titles, save and exit the old game first. The Switch library ignores automatic quit on disconnect. The quick menu's explicit **Quit host app** still closes it after confirmation and can lose unsaved progress.

### More games and covers

Add one application for each game using names like `Switch - Ocean Drive`. For a larger collection, follow [Give every Switch game a tile](lichii-apps.md). The optional helper reads a local directory or a list of files and writes a new review copy of your Sunshine application list. WarpU never needs your game files.

Each idle tile shows the Sunshine app ID. To add your own cover, put a square PNG up to 1024 × 1024 in `sd:/wiiu/apps/warpu/artwork/<ID>.png`, for example `701.png`. Use the number shown by your own host. IDs can change after renaming an app and can collide across computers. Press **X** to reload games and pictures. Without a PNG, WarpU shows the first letter.

**Optional shortcut for one game.** The [two-profile example](client/warpu-switch.conf) still works for fixed Desktop and Switch shortcuts selected with L/R on Home. Match the exact Sunshine app name. You can skip this file entirely when using the library.

## 5. Verify the return path

After a normal disconnect run the [log inspector](verification.md). The **Switch / DSU** line covers the whole event log, even with a shorter frame window. Check subscriptions, expiries, reports sent and I/O errors. A missing total can mean a truncated log or a lost record. A sent report gives no proof of receipt.

| Symptom | Check |
| --- | --- |
| Video works but buttons do nothing | The emulator must subscribe to the Wii U while WarpU is streaming. Verify `dsu_open`, `dsu_subscribed` and a positive `dsu_reports` count in the event log after a normal disconnect. A report count alone cannot prove reception. |
| Buttons work but touch misses | Make the Wii U the first DSU server. Verify pad 0, Handheld mode and the inclusive bounds 0–853 and 0–479. Tap all four corners, drag, lift and tap again. |
| A second controller appears | Check the selected profile, the DSU route and any other virtual controller software. One GamePad supplies both sticks and one touch contact. |
| Reconnect fails | Close other DSU viewers. WarpU leases one receiving port for five seconds after renewal. Wait for expiry and reconnect. If the Wii U's address changed, update both the server entry and controller mapping. |
| The pointer moves on the desktop | Verify the active profile actually uses DSU. Ordinary Direct input can drive the PC mouse. |
| Gyro feels too strong or reversed | Disable motion. Check axes, signs, gain and drift before trying a game that needs aiming. |

Test the Nintendo face buttons by position. WarpU's A/B swap belongs to Direct input. This relay has no separate Switch Capture button or DSU rumble feedback. Hold **L + R + Minus** for 750 ms to disconnect. End the host app separately if you want to switch games.

Only then try motion with **Plus** in the library. The [WarpU mapper](../src/wiiu/dsu_pad.c) assumes turns per second and multiplies by 360. The [reviewed Lichii receiver](https://github.com/zortos293/Lichii/blob/fdc7cdaf/src/input_common/drivers/udp_client.cpp#L254-L267) applies a 1/312 gyro gain and rearranges axes. Measure a physical 90-degree turn around each axis before adjusting sensitivity. See the [sensor test](../tests/dsu_pad/README.md) and [relay diagnostics](../docs/relay.md).
