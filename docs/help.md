# Get help on the GamePad

On **Home** or **Computers**, tap **Help** or click the right stick (**R3**). From a Classic Controller, press **ZR** in Computers, or go to **Home → Down → X**. During a stream, press **L + R + Plus**, release, and choose **Disconnect** to return to the menu. The host can keep the game open.

WarpU chooses a starting topic from the current screen, the last message, the local network check, settings and the previous stream report. It may have only part of the picture. Select any other topic with **Up/Down** or a tap. **L/R** switches between first checks and devices. **X** repeats the local network check. **B** returns to the previous screen. A search interrupted by Help starts again when you return.

**A** follows the label at the bottom. A settings shortcut highlights the relevant row. Use **Left/Right** to edit that row and **B** to cancel or **A** to apply. Use **Minus** on Home to save changes to the SD card.

## Start the right copy

For Homebrew Launcher, use the [experimental RPX package](launchers.md) and its startup checklist. For Aroma, follow these steps.

1. Close the app and back up the existing app folder privately. Put the WarpU `.wuhb` in `sd:/wiiu/apps/warpu/`. Keep a single copy in the app folders. Move the old WUHB elsewhere. Keep your configuration and keys in place.
2. Start the Wii U with Aroma and choose the WarpU icon from the Wii U Menu. If the icon is missing, check the SD folder and Aroma's [Homebrew on Menu](https://github.com/wiiu-env/homebrew_on_menu_plugin) plugin. Confirm the version under **Down → About** on Home.
3. Start Sunshine on the computer. Choose **Find PC** on the console. Both devices should use the same home router. A working Internet connection alone cannot establish that the devices can talk to each other.

The [original Moonlight port](https://github.com/GaryOderNichts/moonlight-wiiu/issues/43) recommends the Aroma menu path for its WUHB. A [historical launcher report](https://github.com/GaryOderNichts/moonlight-wiiu/issues/11) describes a freeze loading an RPX through an old Homebrew Launcher channel. Some users resolved that load failure through Mii Maker. That report leaves the network question open. WarpU uses its HOME return path to choose a hint. That path cannot establish which loader is installed.

![Socket unavailable with a simulated Wii U address](help-launch.png)

## Is the computer missing?

| What you see | Next check |
| --- | --- |
| **Socket unavailable** | The console could not open or bind a local UDP socket. Check the [launch route](launchers.md) for your package. If it persists, run a connection test under Wii U System Settings → Internet. |
| **No IP address** | Check the Ethernet adapter, cable and router, or reconnect to your home Wi-Fi. Press X in Help after the router has had time to assign an address. |
| **Link-local address** | The address begins with 169.254. Check the router and automatic IP assignment before trying a normal home LAN. |
| **Local check passed** | A local socket opened and the Wii U has an address. This check sends no network traffic. It cannot verify the PC, Sunshine, its firewall or discovery. |
| **Computer missing?** | In WarpU Setup on the computer, open **Pair** and find its local IPv4 address. Try **Y** in Computers. Enter only the computer address. Avoid guest Wi-Fi. Keep the firewall on and verify Sunshine is allowed on the private network. |
| **That is your Wii U address** | The numeric address matches this Wii U. Replace it with the computer's address. The number in the top left of Help belongs to the console. |

If manual connection works, check [discovery](computers.md). If pairing fails, close any active game on the computer, open Sunshine's PIN page on that same computer and request a fresh PIN on the console. Keep PINs, keys and screenshots containing network information private.

## The menu works but the game ignores me

1. Open **Local pad test** and choose **Test buttons**. Press A, X, Y, a shoulder button or the D-pad and tap several points on the grid. B returns to Help. The display remembers the last button and last tap until the next test. Any connected controller can supply a button press. The test only checks local menu input.
2. Open **Game controls**. **Enable pad** appears if the profile disabled GamePad input. It restores the pad without changing the route or writing to the card. In Direct mode the GamePad takes player one. To keep the change, press Minus on Home. **View only** suppresses input even with the pad enabled. For ordinary PC games choose **Input route → Direct**.
3. **Windows** — Stream Desktop. On the PC press Win + R, enter `joy.cpl` and open the virtual controller's properties. Move a stick and press a button. If the device is missing, check Sunshine's Input settings and [virtual driver](../server/windows.md). If the device works, check the game's player assignment and other remapping software.
4. **Mac** — Follow [the broker setup](../server/macos.md). Check the broker's permissions and license. Use Virtual HID Control to test a virtual pad and remove the test device before streaming. Seeing a pad in WarpU cannot prove a virtual device exists on the Mac.
5. **Switch games** — Use [Switch / DSU](../server/switch.md). The emulator connects to the Wii U address on UDP 26760, pad 0. Check the subscription in Quick controls, then check the emulator mapping. This route suppresses the ordinary direct controller.

![Local button and stylus test with simulated input](help-pad.png)

![Explicit action for a disabled GamePad](help-disabled.png)

![View only profile with a shortcut to Input route](help-controls.png)

![Mac controller setup on the second Help page](help-mac.png)

## More symptoms

**No picture** suggests an unlocked Desktop, H.264 and an easier 480p30 trial. **Touch input** explains the cursor modes. **No sound** covers the GamePad volume, host output and Mac permission. **SD card** covers backups and log space. **Steam** covers its separate pairing process. For intermittent issues, see [stream measurement](../server/trial.md).

All images on this page come from the host renderer with simulated conditions. Test the launcher, Ethernet adapter, actual game input and on-device text size on a Wii U.
