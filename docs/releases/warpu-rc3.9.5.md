**WarpU RC3.9.5 · Optical Lab** brings four new experiments to Wii U. The normal streaming path remains available without the desktop helper. This is a hardware test candidate for Aroma and Homebrew Launcher.

### Downloads

- **WarpU-RC3.9.5-Aroma.zip** for the Wii U Menu under Aroma, or **WarpU-RC3.9.5-HBL.zip** for an RPX-capable Homebrew Launcher. Pick one and back up your SD folder. Follow START-HERE.txt. Keep your configuration, keys and runtime data.
- **warpu-rc3.9.5.wuhb** for existing Aroma installations.
- **WarpU-Optical-Lab-RC3.9.5.zip** for Windows or macOS with Python 3.11/3.12. Install the updated requirements including pygame-ce. The SD kits also contain desktop sources.
- **WarpU-Lab-RC3.9.5.md** for setup, **WarpU-lamp.png** for optional external LED timing and **SHA256SUMS.txt** for integrity checks.

### Four experiments

1. **Frame pacing** compares 110 optical IDs on the host monitor and GamePad. Unreadable frames can resemble losses. Use a fixed 120/240 fps camera and keep the original timestamps.
2. **Input response** pairs a local GamePad indicator with the streamed SDL response. Physical X and a separately authorized 12-pulse test are supported. A synchronized external LED is required to include the time before the local marker appears.
3. **Spatial response** compares slanted-edge MTF50, chroma patterns and text contrast across point, linear and adaptive filters.
4. **Closed-loop color tuning** scores four range/matrix combinations against native references and rechecks the winner against the original settings in reverse order. Requires a live camera. No automatic changes to the SD profile.

### Before testing

Use a paired Sunshine Desktop on a trusted LAN. Close games and other apps that react to controller buttons. Confirm Full WarpU test with **A** for ordinary measurements. **ZL instead of A** also permits up to 12 synthetic X presses in an owned session. Hide the session code before recording. Disable Live when done. Skip flashing targets if sensitive to rapid changes.

**Validation** · Synthetic optical fixtures, host regression tests, virtual SDL input and package integrity checks passed during development. Real console timing and camera accuracy still need hardware verification. No physical latency improvement is claimed.

[Инструкция на русском](https://github.com/onesparecycle/moonlight-wiiu/blob/warpu-rc3.9.5/docs/autolab.md) · [Changes since RC3.9.4](https://github.com/onesparecycle/moonlight-wiiu/compare/warpu-rc3.9.4...warpu-rc3.9.5)
