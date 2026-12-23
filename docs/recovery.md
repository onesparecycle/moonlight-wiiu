# Recovery on Wii U

Hold **B on the GamePad** until WarpU starts reading settings. This skips the saved profile and automatic connection for this run. WarpU starts with an empty host list, H.264 at 854 × 480, 30 fps, 2500 kbps, stereo SDL audio, compact overlay, diagnostics on SD off and optional tuning disabled. It still needs working graphics, networking initialization and access to the SD and identity files.

At any time on Home open **Down → Y**. Select with Up/Down or touch. A prepares the action, X confirms, B cancels. Loading a profile discards unsaved edits, leaves the current connection and keeps auto-start off. Choose **Home** to try it. Minus redirects a temporary profile to the confirmation screen. **Replace saved settings** keeps the previous file as a backup and writes the current profile, including its whole host list. A new list built from safe mode will replace the previous list.

After testing a normal profile choose **Remember as working**. This saves the complete settings separately in `warpu.conf.good`. It never copies or replaces pairing keys. **Load previous save** reads the normal `.bak`. An unavailable or malformed recovery profile stays unapplied. Automatic migration and identity validation still run. Keep these files private.
