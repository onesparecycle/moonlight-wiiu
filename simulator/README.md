# WarpU Simulator

Open `WarpU-Simulator.html` in a browser with WebAssembly enabled. Save the original file first if your mail or chat app only displays a preview. The simulator works offline, including from a local file. No web server or Wii U is required.

## Try it

- **Feature lab** opens the same settings, dependencies and conflict checks as the console. Try turning on the first option, then inspect the second. Use the footer actions to review and resolve proposed changes.
- **Games** starts empty. On Home press **X**, select a tile, then **Y** to pin it. Press **B** and **L3** to find it. Press **A** to simulate a launch. The Quick controls button opens a menu with Disconnect.
- **Calibration** takes about five seconds here. In the default paired scenario, keep Desktop selected, press **A**, then **X**. Three artificial samples go through the client’s scoring logic. Press **B** to cancel during a run. Results only illustrate the workflow.
- **Appearance** previews language and contrast. **A** saves both to the virtual card. **B** cancels. The language button at the top also switches the browser controls.
- **Scenario** lets you rehearse pairing, try a first launch or inject a fault. For example, choose Socket unavailable and switch the launch path to Homebrew Launcher. See how the Doctor guidance changes. Pairing uses a dummy PIN. Press **A** to simulate accepting it.
- **Virtual SD card** lets you edit `warpu.conf` and run the real parser. Use invented values. **Load & restart** overwrites the virtual copy. To inspect an in-menu save, press **Minus** on Home and use **Read card**. **Download text** downloads the editor contents, including any unsaved edits. The example uses simulated computers.

**Restart** preserves the card in this tab. The First launch scenario has its own initially empty card. Reload the browser page to discard both cards. All card files are held in memory. No real SD card, Sunshine server or network discovery is accessed.

## Controls

Tap the GamePad screen, use the on-screen buttons or connect a controller recognized by the browser as a standard gamepad. Use the right face button for A and the bottom face button for B. The left analog stick operates the IP wheels. Some browsers restrict gamepad access from local files.

| Keyboard | GamePad |
| --- | --- |
| Arrows, A, B, X, Y, L, R | Corresponding buttons |
| Enter, Esc | A, B |
| Shift + L, Shift + R | ZL, ZR |
| G, H | L3, R3 |
| Minus, Equals | Minus, Plus |
| Q during a simulated stream | L + R + Plus |

With Quick controls open, hold **X** to hide the panel and release it to return. Comparing RC3.9 colors requires live video on a Wii U. On the separate **Quit host app?** confirmation screen, **X** confirms quitting.

## Build and test

From the repository root or the extracted **Source & licenses** archive, use Zig 0.13.0 with its bundled libc sources and notices, and Python 3.10 or later. A Python virtual environment with the official Zig compiler wheel also works.

```sh
python3 -m pip install ziglang==0.13.0 playwright
python3 -m playwright install chromium
export ZIG="$(python3 -c 'from pathlib import Path; import ziglang; print(Path(ziglang.__file__).parent/"zig")')"
sh simulator/build.sh
python3 tests/simulator/test.py simulator/out/WarpU-Simulator.html
```

With a standalone Zig installation, put `zig` on PATH and omit the ZIG variable. To use an existing browser, set `CHROMIUM` to its executable. Dependency installation may need network access. The build itself uses local sources. The HTML embeds the Wasm module and a ZIP with matching source and notices. Only the HTML is needed for use.

The browser test opens the HTML with networking disabled. It exercises desktop and phone layouts, touch, keyboard, a simulated standard gamepad, menu navigation, the virtual card and fault scenarios. Physical controls, real-world font rendering and performance still need device tests.

## How it works

The build compiles the production C menu, IP controls, settings, profile parser, shelf, diagnostics, calibration and Quick controls to WebAssembly. `bridge.c` supplies synthetic peers, sessions and trial data. `panel.c` adapts Quick controls to a single browser thread. `canvas.js` draws on a 1280 × 720 canvas with browser fonts. `sd.js` supplies the small subset of WASI file operations needed by this build.

The preview does not decode video, generate audio, benchmark hardware or measure latency. Automatic host connection, discovery, Wake, game lists, PIN acceptance, stream transitions and error scenarios are simulated. The shortcuts can jump directly to pages. Use the GamePad controls to test normal navigation.
