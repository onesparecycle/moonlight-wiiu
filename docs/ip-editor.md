# Wii U system controls and IPv4 editor

This kit contains the immediate-mode UI and IPv4 editor from Moonlight Ultimate RC3.1. The input model, rendering, Wii U adapter and host demonstration are separate. The controls can be used without the streaming client. Code in the kit is distributed under the GPL. See LICENSE and the individual source headers. The Wii U renderer and shaders come from [Moonlight Wii U](https://github.com/GaryOderNichts/moonlight-wiiu).

## Try it on a computer

The [scripted sample](../samples/ip_editor/README.md) draws three screens using the actual production renderer and simulated inputs. On a Debian or Ubuntu host with GCC, FreeType development headers, pkg-config, DejaVu Sans and ImageMagick, run these commands from the kit root.

```sh
for test in system_ui ip_wheel ip_hints ip_editor; do sh tests/$test/run.sh; done
SANITIZE=1 sh samples/ip_editor/run.sh
```

Open the images in build/ip_editor. The sample does not need a console, SDK, keys or host. The main repository also exercises the adapter against simulated VPAD and KPAD reports. Run `sh tools/export-system-ui.sh` in the full repository to regenerate the kit from a committed revision.

## Controls

| Intent | Action |
| --- | --- |
| Change one number | Select it with left or right. Use up or down for one step. L subtracts ten and R adds ten. Each number wraps independently. |
| Move quickly | Tilt the left stick up or down. The speed increases with deflection. Hold ZL or ZR to accelerate automatically. Release to stop. Return the stick to center to change axis. |
| Use the stylus | Tap the upper or lower arrow for one step. Drag the middle to pull a neighboring number into the center. The original column keeps the gesture even if you cross a dot. |
| Start from a hint | Tap a suggestion or press Y repeatedly. A star is a placeholder. Check every number against the computer before connecting. |
| Enter the whole address | Press + and tap digits, or use the D-pad and A. Move between fields with L, R or a tap. Y deletes a digit. Press + or OK to copy the keypad draft to the wheels. B discards the entire keypad visit. |
| Use a host name in Moonlight | X opens the keyboard. Use a tap or D-pad and X to type. Press + to complete a matching configured name, Y to delete or minus to clear. A applies the text. |
| Review and connect | A accepts a local number. A public or carrier-shared number entered in this dialog requires A again after review. B goes back. The editor never opens a connection itself. |

## Suggestions and limits

A valid existing IPv4 address wins on entry. Otherwise the editor uses the console's assigned private prefix when available. Without that information it offers 192.168.1.100 as a draft. The last number is an editable guess. The local mask determines subnet membership and local network and broadcast exclusions. A nonstandard mask can make .0 and .255 valid hosts.

The four suggestions favor the local prefix and configured hosts on the same subnet. Edits lock individual numbers against later suggestions. A saved public address can appear, but the control never invents a public IP. It does not scan a LAN, request a public IP, or send partial names to a resolver. Numeric checks reject self, loopback, multicast, known network or broadcast destinations and common reserved ranges. These checks guide entry and do not filter DNS results or other connection paths.

Moonlight uses its normal host resolver when connecting by name. Matching a configured address activates its existing profile. An unknown address updates the current slot for this session. Minus on Home saves it. A Steam profile requires a private IPv4 address. A hostname needs a resolver that knows the name. Local multicast name resolution depends on the network and platform.

## Embed the controls

The paths below are relative to the project or kit root. The C interfaces live in src/wiiu.

1. For controls alone include system_ui.h and supply the five drawing functions in [the UI guide](system-ui.md). The bundled font.c uses the Wii U shared font, FreeType, WUT and GX2. Its shader sources and embedded bytecode are included. No system font is distributed.
2. For the editor model compile ip_editor.c, ip_wheel.c and ip_hints.c as C11 and link libm. The state machine has no SDK, graphics or network dependency. Add ip_view.c for the bundled screen. Supply one IpEditor per dialog. Keep the saved strings and pointer array alive for the lifetime of the dialog.
3. On Wii U initialize the socket and controller services in the host app. Use ip_platform_local once when opening. Feed ip_platform_begin once for each poll, including missing VPAD reports. Merge Pro and Classic controllers with ip_platform_extension. Read ip_platform_input after the poll. Map physical direction and shoulder masks into IP_WHEEL_* and supply one touch edge per contact. Preserve the distinction between no report, invalid held touch and release.
4. Redraw on open or IP_REDRAW. ip_editor_draw owns the entire canvas. Present the completed texture with your renderer. Return to your application's previous screen on IP_CANCEL. Handle IP_KEYBOARD in your app. For IP_CONNECT call ip_format on the wheel's four octets, then let the caller decide what to do. No call commits to storage.

The full repository's menu.c implements this integration. The standalone sample illustrates the public API without any streaming dependencies. See [wheel timing](ip-wheel.md), [address ranking](ip-hints.md) and [Wii U input](ip-platform.md). The portable models and samples can run on a host. Final controller feel, system-font spacing, live Ethernet settings and frame timing require console tests.
