# WarpU Home RC3 · Windows TV mode test

From Home press Plus. On Resolution, press ZL for GamePad only (854×480 at 60 fps, 3500 kbps) or ZR for TV and GamePad (1280×720 at 60 fps, 7000 kbps). Press A to apply for this session, Plus to save, or B to cancel. For experimental 1080p60 choose the resolution and bitrate manually.

Enable **Check PC TV mode** in Feature Lab, Display color (home_check_tv = true), SD logging and TV video. Select 1280×720 or 1920×1080 at 60 fps. Connect to a paired WarpU Home on Windows. After first pairing, refresh the PC or reconnect for the secure server information. Launch a game, stop streaming without quitting the game, then resume. Repeat with GamePad only and with stock Sunshine.

Only a paired HTTPS serverinfo response advertising WarpUHomeMode equal to 1 enables the extension. Send warpuOutput=tv-test-v1 on launch and resume for eligible requests only. Keep sops=0. The optional WarpUHomeTV reply describes the Windows primary display driver test. Record home_mode_v1 (capability), home_tv_requested and home_tv_driver_test (1 supported, 0 unsupported, -1 unknown or skipped). Missing replies and older servers leave streaming intact. No host mode change. This test says nothing about actual HDMI output, decoded frames, network throughput or presentation latency.
