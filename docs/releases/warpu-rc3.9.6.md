**Desktop Optical Lab for Windows and macOS** • RC3.9.6 is a hardware test candidate. This update focuses on the host tools. Console input, decoder and shader behavior are unchanged from RC3.9.5.

### Start here

- Pick **WarpU-RC3.9.6-Aroma.zip** or **WarpU-RC3.9.6-HBL.zip**. Back up the SD directory and follow START-HERE.txt. The standalone **warpu-rc3.9.6.wuhb** is available for existing Aroma users.
- Download **WarpU-Optical-Lab-RC3.9.6.zip** for the desktop tools alone. With Python 3.12 installed, start WarpU-Studio.cmd or WarpU-Studio.command. First launch downloads Python dependencies. The interface and setup guide are in Russian.
- **WarpU-Lab-RC3.9.6.md**, **WarpU-lamp.png** and **SHA256SUMS.txt** provide instructions, an optional LED target and integrity checks.

### New in the lab

- Discover cameras, preview a target and check framing, focus, contrast and clipping. Open a recorded MOV or MP4 for offline analysis.
- One camera is sufficient. A second camera can independently check the primary color choice and veto an inconclusive result. No SD settings are changed.
- Receive a trusted local MJPEG feed directly. A compatible source is required. There is no bundled iOS app. Use original 120/240 fps recordings for timing.
- Optional developer utility for the Sunshine macOS fork and OJD 0.9.3. See the [version and signing notes](https://github.com/onesparecycle/moonlight-wiiu/blob/warpu-rc3.9.6/docs/mac-ojd.md). The helper does not install a driver or change system protections.

Use Full WarpU test only on a trusted LAN. Confirm with A for normal measurements. ZL separately permits up to 12 X pulses in an owned session. Close controller-sensitive apps and hide the code before recording. Skip flashing tests if sensitive to rapid changes.

Synthetic measurements and desktop tests do not establish physical timing, camera compatibility or successful HID delivery on a real Mac. Please share measurement JSON without session codes or private footage.

[Инструкция](https://github.com/onesparecycle/moonlight-wiiu/blob/warpu-rc3.9.6/docs/autolab.md) · [Changes](https://github.com/onesparecycle/moonlight-wiiu/compare/warpu-rc3.9.5...warpu-rc3.9.6)
