# WarpU and DSU on a wired Wii U

The optional DSU route sends GamePad input directly to an emulator. The console runs WarpU and streams H.264 and Opus from Sunshine. The emulator on the same host can subscribe directly to GamePad data over DSU (Cemuhook UDP). No USB radio board is required. The DSU server is disabled by default.

For Switch games, follow the [Lichii setup](../server/switch.md) to create a dedicated Handheld profile and set the touch bounds.

For the dedicated library in RC3.3, use a paired Sunshine connection and press **Right** on Home. Choose an entry named `Switch - <title>` on the host. WarpU strips the prefix in its grid and enables DSU for just that launch. In the quick panel, **Waiting for DSU** indicates no active lease and **DSU subscribed** indicates a current subscription. Neither state can prove that a game used a report.

## First test with manual DSU routing

1. Merge the archive's `wiiu` folder into your SD card. See the [migration guide](migration.md) before upgrading. The new executable lives at `sd:/wiiu/apps/warpu/warpu-rc3.3.wuhb`. Settings live in `warpu.conf` alongside it. The example is safe to leave alone.
2. Launch **WarpU** in Aroma. Press **Y** and use the Sunshine computer's numeric LAN IPv4 address. Pair with **A**. For the first run, leave the input route on Direct. Stream a moving scene at 854 × 480, 60 FPS and 3500 kbps. Hold **L + R + Minus** for 750 ms to stop.
3. On the host, use a separate emulator profile. Enable UDP controller input and add the **Wii U console's LAN IPv4 address** on **UDP 26760** as the first DSU server. Choose pad 0. Use a handheld controller in undocked mode. Set touch bounds to X 0–853 and Y 0–479. The desktop and the emulator must run on the same host for this test.
4. On the console, open **+ → Tuning → Input route** (last row). Choose **DSU**, then **A** to try it or **+** to save. Start streaming. The UDP endpoint runs during the streaming session. If the emulator did its initial discovery earlier, refresh its controller list while the stream is active.
5. Check every button, stick centers and all four touch corners. A GamePad tap should not move the host mouse. Hold a direction and disconnect. Confirm that the direction releases and the next connection starts neutral. Only then try **DSU + motion**. See the [sensor test](../tests/dsu_pad/README.md).
6. Exit normally and inspect the matching CSV files in `sd:/wiiu/apps/warpu/logs/`. The desktop tool runs with `python3 tools/inspect_logs.py /path/to/logs` or `py -3 tools/inspect_logs.py /path/to/logs` on Windows.

### Configuration equivalents

| Menu choice | viewonly | dsu | dsu_motion |
|---|---|---|---|
| Direct | false | false | false |
| View only | true | false | false |
| DSU | false | true | false |
| DSU + motion | false | true | true |

View only always wins. DSU uses the GamePad exclusively. Keep `disable_gamepad = false` and `remote = auto` or `no`. A DSU session advertises zero Moonlight controllers and suppresses normal Moonlight mouse, touch and pad events. Xbox button swaps and host rumble apply to the ordinary pad route. With ZR, DSU suppresses Steam HID as well. The disconnect shortcuts remain local. Switching back to Direct restores regular controller support.

### Trust boundary and diagnostics

Use a trusted LAN. DSU input is unencrypted and unauthenticated. Never forward port 26760 to the internet. This implementation accepts packets only from the selected host IPv4 address in 10/8, 172.16/12 or 192.168/16. IP filtering does not authenticate a sender. It supports a single subscribing UDP port for five seconds after each renewal. A different emulator process may need to wait for the lease to expire. Loss of fresh samples for 100 ms sends neutral controls. A clean disconnect makes one final best-effort release. Network loss can prevent that packet from arriving.

The DSU packets use a synthetic device ID and MAC address. Logs contain numeric counters and status codes. Keep keys, host profiles and raw diagnostic sessions out of public commits.

| Event | Interpretation |
|---|---|
| dsu_open | The local socket opened. |
| dsu_subscribed | The host requested pad reports. |
| dsu_reports | This many reports were sent. Receipt at the host is unconfirmed. |
| dsu_motor_probes | Valid optional motor-count queries from the selected host, summed across slots. WarpU never replies to them. They do not register or renew pad input. |
| dsu_rejected | Packets failed validation, address filtering or the single-client rule. |
| dsu_expired | The host stopped renewing its subscription. |
| dsu_stale | The console sent neutral state after a gap in fresh samples. |
| dsu_unavailable | Check numeric host address, remote mode, GamePad availability and socket errors. |
| dsu_io_errors | Count of send or receive failures. The first error has a separate numeric event. |

## What transfers from Lichii

The source reviewed was [Mendeln00/lichii-wiiu-gamepad at fe49e11](https://github.com/Mendeln00/lichii-wiiu-gamepad/tree/fe49e11d44b8d601adf509ff4d342597b1781926). Its [Wii U plan](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/wiiu/README.md) proposes a Moonlight relay. Its [working path](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/architecture.md) uses Toffee with a PC and an ESP32-C5 board to replace the console. That requires different capture, radio, audio and encoding code. Its latency measurements do not predict this client's performance.

WarpU uses an independent implementation using the [DSU protocol](https://github.com/v1993/cemuhook-protocol/tree/82bf8a8) and the project's [button layout](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/input-mapping.md). Their [DSU notes](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/adr/0003-eingabe-ueber-dsu.md) describe stale input handling in Lichii build 453 and touch on the first server's pad zero in build 457. Prefer a version with both fixes. For their Windows host module, use the Wii U IP in the DsuServer parameter and set TouchDevice to `min_x:0,min_y:0,max_x:853,max_y:479`. The Toffee defaults target another device.

A separate host display, dedicated audio endpoint, and an isolated emulator profile could let someone keep working on the PC. Those are host features. RC1 includes no display or audio drivers, emulator binaries, game files, console keys, Windows installers or auto-launch service. No live Lichii compatibility, motion calibration, GamePad latency or hardware stability is claimed.
