# A minute of motion

## Try the host on its own

Open [Motion](motion.html) locally in a desktop browser. Set the display to the refresh rate you intend to capture. On a laptop, plug in power and keep the tab visible.

1. Press **F** for full screen. Use **1** for 60, **2** for 59.94 or **3** for 30. Watch the moving markers. The selected rate changes the pattern only. Set the actual display refresh in the OS.
2. Start at low volume. **M** toggles alternating stereo clicks and visual cues. Check the sides by ear. Press **Space** or a controller button to light up the flash. Some browsers require a click and a controller press before exposing a gamepad. A DSU feed to an emulator does not create a browser gamepad.
3. Press **R** for 15 seconds of warm-up and a measured minute. Keep the tab in front. The pattern continues after the numbers freeze. Browser Hz counts animation callbacks. Drawn FPS counts distinct target slots drawn. Skipped estimates missed slots. Investigate a poor local result before adding capture or a network.

These figures describe the browser. The compositor, encoder, network and GamePad can each change the outcome. A high refresh display may produce more callbacks than the target. For a first comparison, choose a fixed 60 Hz display mode and the 60 pattern.

## Run the same scene through WarpU

1. Set **Logs** to **Summary** or **Per frame**. On a wired LAN, start with 854 × 480, 60 FPS and 3500 kbps. Stream Desktop with Motion in front, or load a repeatable scene in a game. Check the stream has continuous motion.
2. WarpU starts automatically on the first completed video draw when logging or the overlay is enabled. To discard menus and loading, open **L + R + Plus**, release all three and press **Y** in Quick controls. This closes the panel and arms a new trial on the next draw. Only the last trial survives. The two timers are independent. There is no need to press R on the host for the client test.
3. Allow 15 seconds for warm-up and a full 60 seconds of play. Wait for **Test complete** in Quick controls, then choose **Disconnect**. Keep the SD card inserted while WarpU closes its files. At Home press **Left** or tap **Report**. **X** shows gap and error counts. **Y** opens instructions. The next stream replaces this report.
4. Open [Compare](compare.html) locally. Select up to eight matching *-events.csv files, each up to 8 MiB, from the logs folder. Choose A and B. Use the built-in simulated examples to practice without a console. The page processes files in memory. Keep the raw logs private.

If both diagnostics are off, there is no trial. Overlay alone gives a local report without a CSV. Summary logging is enough for comparison. Per-frame logging adds the data for a deeper investigation with the Python inspector. If the run stops during warm-up, restart and let it finish.

## Read the result

- A full run counts completed client draws in the 60 seconds after warm-up. The 60 bars show one second each. A full minute with 3540 draws gives 59.00 FPS even if the last second is frozen.
- P50, P95 and P99 describe intervals between draws inside the window. At 60 FPS a regular interval is about 16.67 ms. The longest gap and cumulative counts over 33.333, 50 and 100 ms include silence at both edges. A single 120 ms freeze contributes to all three counts.
- A short run uses only its measured duration. Treat short runs and any telemetry loss as diagnostic clues. Loss is flagged across the entire session, even before a restart. Missing final records can mean the SD write failed or the session never closed cleanly.
- Repeat three times with the same scene and input route. Change one variable, such as 3500 to 3000 kbps, and repeat. Check gaps as well as FPS. A flat chart can still contain repeated source images.

For a button-to-screen estimate, film the physical button and GamePad together at high speed. Count camera frames from the press to the first visible flash and divide by camera FPS. At 240 FPS each frame spans about 4.17 ms. Repeat at least ten times. This includes the browser and display and depends on how you identify the button press. It cannot isolate network latency.
