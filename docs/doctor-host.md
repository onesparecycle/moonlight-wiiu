# WarpU Doctor on the computer

1. Open **WarpU Setup → Doctor** on the gaming computer. Click **Check again** after a change. The host checks show whether a private address exists, whether the Sunshine process was found and whether the local default settings port answered. Custom locations, missing settings and complex configurations can leave a check unresolved. A driver entry does not establish licensing or activation.
2. On Wii U choose **Help → Y**. Press X to check SD access and the local network. Select **GamePad route**. Use **Direct**, enable GamePad and turn off View only. DSU is a separate route for compatible emulators. Pair with Sunshine and stream **Desktop**.
3. Focus the Doctor tab. Select **Larger prompts** if needed. Leave other controllers untouched. Press and release A, B, X or Y. With the left stick move right, center, left, center. Use the same controller throughout. The test allows 45 seconds after the first press. Losing focus, disconnecting, or mixing controllers can interrupt it. Restart the test to try again.
4. Watch the moving dot **on the GamePad**. Play the left and right tones. Confirm picture and stereo separately on the page. These are your observations. The checks cannot measure the panel, physical speakers or latency.
5. Choose **Save report** before changing page, language or host settings. The plain-text file contains coarse checks and your answers. It excludes names, paths, IP addresses, button data, configuration values and pairing credentials. Review before sharing. No report is sent to a service.

## Interpreting a failure

- **Buttons work on Wii U but no input reaches the browser.** Close Quick controls. Check the browser has focus, press and release a face button and try again. Open Sunshine → Configuration → Input. On Windows check the virtual controller in joy.cpl during the stream. On Apple silicon check Virtual HID Broker permissions and licensing. Remove any synthetic test pad before retrying.
- **The sequence passes but the game ignores you.** A browser can see a physical controller connected to the computer too. Repeat using only the Wii U GamePad. Check the player slot, controller type and Steam Input.
- **Black or frozen picture.** Check the selected display and an unlocked desktop. On Mac check Screen & System Audio Recording permission. Retry a simple desktop at 480p30.
- **No sound.** Check the GamePad volume, host output and Sunshine audio streaming. On Mac review the Audio Sink setting before clearing it for the system mix. Check [Mac setup](../server/macos.md) or [Windows setup](../server/windows.md).

## Scope

The host wizard only listens on loopback. The stream carries input and the displayed browser image. No extra LAN port, discovery endpoint, credential or pairing token is needed. The settings check reads a bounded copy of the default configuration, keeps only fixed status categories and leaves the file untouched. It does not authenticate to Sunshine. Browser evidence cannot distinguish the physical origin of input.

The separate offline walkthrough includes **Simulate input** for trying the prompts without a console. Its reports are marked DEMO. The live helper contains no simulated controller. Browser tests exercise synthetic inputs and faults. Confirm physical forwarding, audio, permissions and native application launch on each target before relying on them.
