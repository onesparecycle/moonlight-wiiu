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
| **Y** Restart test | Discard the current trial, close the panel and start fresh on the next video draw. Available when logging or the overlay is enabled. |
| Disconnect | Return to the WarpU menu and leave the host app running. |
| Quit host app | On Sunshine, press **A** to open the confirmation and **X** to quit the active app. Press **B** to leave the confirmation. |

![Quick controls during a simulated trial](quick-controls.png)

Check the timer above the panel hints. Once it shows **Test complete**, disconnect normally and choose **Report** on Home. [How to compare runs](../server/trial.md).

The volume starts at 100% for each stream. The HUD starts in the configured
state. Quick controls leave the saved profile settings in place.

The panel uses GamePad buttons. It does not pause the game. If the saved overlay is off, the HUD row reads Disabled. Earlier shoulder presses can reach the game before the full shortcut is recognized. After recognition all game input routes receive neutral reports or remain silent until release. Use the panel's Disconnect action to override quit-on-exit for this session. Keep `quitappafter = false` for the same behavior on the old shortcut.
