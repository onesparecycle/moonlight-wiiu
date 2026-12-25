# In-stream quick controls

Press **L + R + Plus** on the GamePad during a stream, then release the buttons.
The controls appear over the stream. Move with **Up/Down**, select with **A**,
and press **B** to resume. Release the buttons after closing the panel before
sending input to the host again.

| Control | Action |
| --- | --- |
| Resume | Close the controls and return to the game. |
| Performance HUD | Show or hide the configured overlay for this stream. |
| Volume | Use **L/R** or **Left/Right** to adjust Wii U audio in 5% steps. |
| **Hold X** for RC3.9 colors | Preview the previous color conversion on the live stream. Release **X** to return to the same row. |
| **Y** Restart test | Discard the current trial, close the panel and start fresh on the next video draw. Available when logging or the overlay is enabled. |
| Disconnect | Return to the WarpU menu and leave the host app running. |
| Quit host app | On Sunshine, press **A** to open the confirmation and **X** to quit the active app. Press **B** to leave the confirmation. |

![Quick controls during a simulated trial](quick-controls.png)

## Compare colors on Wii U

Choose a still scene with dark shadows, bright highlights and a few strong colors. Open Quick controls and release the opening buttons. **Stay on the main panel.** On the separate **Quit host app?** screen, **X** confirms quitting. Press **B** there to go back first.

Hold **X** to see RC3.9 colors without the panel or HUD. Release **X** to see the current display settings again. Compare the same detail on the left of the picture, where the panel won’t cover it. The comparison works on both active displays as new frames arrive. It leaves the host, profile, selection and HUD setting unchanged.

If **Display levels** is already **Legacy**, both views use the same conversion. This can also happen with Steam when both display settings are **Auto** and the stream supplies no usable color information.

## Trial and session settings

Check the timer above the panel hints. Once it shows **Test complete**, disconnect normally and choose **Report** on Home. [How to compare runs](../server/trial.md).

The volume starts at 100% for each stream. The HUD starts in the configured
state. Quick controls leave the saved profile settings in place.

The panel uses GamePad buttons. It does not pause the game. If the saved overlay is off, the HUD row reads Disabled. Earlier shoulder presses can reach the game before the full shortcut is recognized. After recognition all game input routes receive neutral reports or remain silent until release. Use the panel's Disconnect action to override quit-on-exit for this session. Keep `quitappafter = false` for the same behavior on the old shortcut.
