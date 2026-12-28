# WarpU Home RC3 · Windows TV mode test

From Home press Plus. On Resolution, press ZL for GamePad only (854×480 at 60 fps, 3500 kbps) or ZR for TV and GamePad (1280×720 at 60 fps, 7000 kbps). Press A to apply for this session, Plus to save, or B to cancel. For experimental 1080p60 choose the resolution and bitrate manually.

Enable **Check PC TV mode** in Feature Lab, Display color (home_check_tv = true), SD logging and TV video. Select 1280×720 or 1920×1080 at 60 fps. Connect to a paired WarpU Home on Windows. After first pairing, refresh the PC or reconnect for the secure server information. Launch a game, stop streaming without quitting the game, then resume. Repeat with GamePad only and with stock Sunshine.

Only a paired HTTPS serverinfo response advertising WarpUHomeMode equal to 1 enables the extension. Send warpuOutput=tv-test-v1 on launch and resume for eligible requests only. Keep sops=0. The optional WarpUHomeTV reply describes the Windows primary display driver test. Record home_mode_v1 (capability), home_tv_requested and home_tv_driver_test (1 supported, 0 unsupported, -1 unknown or skipped). Missing replies and older servers leave streaming intact. No host mode change. This test says nothing about actual HDMI output, decoded frames, network throughput or presentation latency.

## Optional Home feedback

In Feature Lab → Display color turn on Home feedback and either overlay or logging. Use Per frame SD logging for a paired trace. The default is off. Only paired HTTPS discovery advertising WarpUFeedback=1, launch or resume with warpuFeedback=1 and an acknowledged positive WarpUTrialID allow reporting. The client stores that temporary number as home_trial_id in events. No identity or pairing key is sent in the report.

One numeric window per second goes over the existing encrypted Sunshine control channel. The message is best effort. A missing window is unknown. The loss field counts missing telemetry samples, never network loss. See the Home protocol documentation for units. Turn off Home feedback and reconnect to stop sending.

When launch or resume also acknowledges WarpUNetwork=1, an independent transport report follows each metrics window, including windows with zero submitted frames. Data shard counts cover observed blocks only. Frame gaps include wholly unseen frames between observations and staged frames abandoned because an entire continuation block was missing. The latter have no measurable missing-shard count. IDR requests count decoder or loss recovery requests before coalescing. Frame jitter measures mean absolute deviation of first-block arrival spacing from the RTP clock in microseconds.
