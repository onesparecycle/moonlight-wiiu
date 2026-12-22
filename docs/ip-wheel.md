# IPv4 wheel controls

Each number wraps between 0 and 255. Changing one number never carries into its neighbor.

| Control | Effect |
| --- | --- |
| D-pad left or right | Select the previous or next number, wrapping across all four |
| D-pad up or down | Add or subtract one per press |
| R or L | Add or subtract ten per press |
| ZR or ZL | Add or subtract one immediately, then hold to accelerate |
| Left stick up or down | Tilt slightly for fine adjustment or fully for fast scrolling |
| Left stick left or right | Move the selection, then hold to repeat |
| Stylus | Start on the center number. Drag down to increase it or up to decrease it |

Return the stick to center before switching direction. The editor keeps the nearest whole number when you release. A tap on an arrow moves one step.

## Reusing the control

The C11 model in `src/wiiu/ip_wheel.h` owns no global state. Keep one `IpWheel` per dialog. Call `ip_wheel_reset` with four bytes in display order and a zero-based cursor. The initializer copies its inputs.

- Feed `ip_wheel_poll` fresh samples, including neutral frames. Provide a wrapping millisecond clock, separate pressed and held masks, and stick axes normalized to ±1. Positive means up or right. Skip polls with no fresh input.
- For a tap call `ip_wheel_step` with a signed delta, or zero to select. For dragging, call `ip_wheel_drag_begin` once and pass each subsequent valid Y coordinate to `ip_wheel_drag`. The final parameter is pixels per step. Increasing it gives finer control. Keep the original wheel captured and skip pad polling until release.
- Call `ip_wheel_cancel` on pen release and when hiding the control. This stops movement and clears the fractional offset while preserving the draft. To discard the draft, reopen with the original address.
- Redraw when any update returns true. The active row is `wheel.octet[wheel.cursor]`. Add `wheel.offset` to obtain its fractional position. Always apply the four bytes directly. A positive offset points toward the next higher number.

## Timing and checks

Vertical motion engages at 28% tilt and stops at 20%. A cubic speed curve covers 4 to 200 values per second. Horizontal motion starts at 62%, repeats after 420 ms, then repeats every 180 ms. Triggers allow 250 ms for a tap before accelerating from 4 to 200 values per second over two seconds. The integrator carries fractional travel between samples. There is no inertia.

The stick must center after dialog entry, conflicting buttons or a gap over 150 ms. Triggers require a new press after interruptions. Axis locking prevents a diagonal motion from moving the selection and then changing its value.

Run `sh tests/ip_wheel/run.sh` from the project root on Linux with a C11 compiler and ASan/UBSan. The tests replay 30, 60 and 120 Hz traces, irregular samples, a wrapping timer, noisy and invalid axes, button chords, modal transitions, drag reversals and changes in precision. They check movement and redraw decisions. On hardware, check stick centering, responsiveness and stylus sensitivity on the GamePad.
