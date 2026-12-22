# Wii U address editor input and network data

The editor reuses the menu's existing controller poll. Each call to
`wiiu_input_buttons_triggered()` reads the GamePad once and each of the four
KPAD channels once. Call `ip_platform_input()` immediately afterwards on the
menu thread. It returns a copy and does no I/O. Streaming uses its own poll.

- Use the returned button edges for actions and `hold` for current levels.
  Pro and Classic controllers use the same VPAD button masks as the GamePad.
  The wheel uses only the D-pad and L, R, ZL and ZR masks. Stick emulation
  flags must never add a digital step to analog movement.
- Feed the wheel only when `fresh` is set. Both axes come from the stick with
  the greatest single-axis deflection. The GamePad wins ties. If the moving
  controller misses a report, an idle second controller cannot release it.
  The adapter remembers the input source for up to 150 ms. It never repeats
  the previous packet. The next fresh report supplies elapsed time, and the
  wheel cancels motion after a longer gap.
- Use `touch_fresh` independently of `fresh`. A contact ends when a new GamePad
  report has `touched` clear. While a finger is down, use coordinates only when
  `valid` is set. The bounds are 0–1279 and 0–719 in menu pixels. The one-tap
  menu path continues to emit at most one event per contact.

## Local address

Call `ip_platform_local()` when entering the editor. WUT's socket runtime
owns Auto Connect. The adapter reads the active address with
`ACGetAssignedAddress`, then asks the Wi-Fi and Ethernet interfaces for their
assigned address. Only a matching interface can supply a mask. Both values
are stored as four bytes in display order. An absent address clears the
result. An unavailable or noncontiguous mask leaves the address usable and
the mask zero.

The adapter opens no socket, reads no saved connection profiles and makes
no DNS requests. The installed WUT resolver has no per-request timeout or
cancellation argument. A blocking lookup inside the current job runner would
delay cancellation until the worker returned.

## Verification

Run `sh tests/ip_platform/run.sh` from the repository root. The host test
uses the production polling function, touch handler, wheel and IPv4 helpers
with simulated SDK responses. It checks read counts, stale reports, timer
wrap, drag validity, mixed-controller motion and address byte order. It sends
no network traffic.

On hardware, compare the local address and mask with the router's active
assignment on Wi-Fi and on Ethernet. Try a Pro or Classic controller with
the GamePad resting on a table, then confirm that releasing ZR or centering
the stick stops motion. Drag a value towards the panel edge and lift. Check
that the next contact starts a new gesture.
