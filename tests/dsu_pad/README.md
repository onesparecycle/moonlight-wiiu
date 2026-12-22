# GamePad to DSU mapping

Run `tests/dsu_pad/run.sh` from the repository root. The host test mocks VPAD input and calibration, then passes samples through the real wire encoder. It covers the Nintendo face buttons, D-pad, shoulders, triggers, stick buttons, Plus, Minus, HOME, stick sweeps, touch continuity, release, motion units and little-endian pad bytes. Build the client against WUT to check the actual field layout.

## Hardware checks

1. Check each Nintendo button by name in a DSU viewer. Moonlight's A/B swap has no effect on DSU. HOME is a separate field. Leave the local disconnect shortcut available.
2. Rest the sticks, then sweep each one. The center is 128, the endpoints are 0 and 255, and up is positive. The mapper adds no deadzone.
3. Set the receiver's touch bounds to X 0–853 and Y 0–479, inclusive. Use the center and each corner, drag across the screen, lift, and tap again. A new accepted contact gets a new ID. The mapper keeps the last good point through transient invalid coordinates while the pen remains down. A release always ends contact.
4. Motion is **experimental**. Enable it solely for an orientation check first. With the GamePad flat, screen up, expect acceleration near (0, −1, 0) g and angular rates near zero. Rotate around each axis independently by about 90 degrees. Integrate each rate against report timestamps. Verify the magnitude and direction for pitch, yaw and roll in the receiver. Check drift separately before adjusting bias. With motion off all six sensor fields must be zero.

The motion conversion inverts the DSU input conventions of Cemu's [DSU provider](https://github.com/cemu-project/Cemu/blob/cf79c58637cdac3b136f975d8141a925cd706095/src/input/api/DSU/DSUControllerProvider.cpp#L353-L362) and [VPAD sample conversion](https://github.com/cemu-project/Cemu/blob/cf79c58637cdac3b136f975d8141a925cd706095/src/input/motion/MotionSample.h#L137-L157). It assumes VPAD acceleration in g and gyro in turns per second. The host tests validate the math. Physical axes, signs, gain and zero drift still require a console test.

The [Lichii mapping table](https://github.com/Mendeln00/lichii-wiiu-gamepad/blob/fe49e11d44b8d601adf509ff4d342597b1781926/docs/input-mapping.md) describes the button positions. Toffee's raw stick, motion and touch ranges apply to its separate bridge. This mapper receives console-calibrated VPAD data.
