# Which WarpU download should I use?

Pick the launcher you already use. Keep the SD backup on your computer. There is no need to change your console environment to try WarpU.

| Your usual starting point | Package | How to open WarpU |
| --- | --- | --- |
| Aroma on the Wii U Menu | **Aroma** | Choose the WarpU icon. This is the primary test path. |
| An existing RPX-capable Homebrew Launcher, including a configured Tiramisu setup | **HBL** | Open Homebrew Launcher. If Mii Maker already opens HBL, use it. Pick the card below. This path is experimental. |
| An older launcher that only runs ELF programs | Neither package works through that loader. | Renaming the file cannot add RPX support. |

![WarpU card in the HBL package](../res/hbl/icon.png)

[HBL 1.4](https://github.com/dimok789/homebrew_launcher/releases/tag/1.4) added support for RPX files on SD. The underlying loader must also support RPX. The [Tiramisu instructions](https://github.com/wiiu-env/Tiramisu#usage) distinguish the launcher itself from the programs it runs. Leave the launcher's own files in place. The [Aroma menu plugin](https://github.com/wiiu-env/homebrew_on_menu_plugin#usage) can hide an RPX with a matching WUHB. A second version with a different filename can still show up.

## Put one build on the card

Exit WarpU. Back up the entire `wiiu/apps/warpu/` folder privately. Move older WarpU executable files outside the scanned folders. Keep settings, artwork, keys and runtime files. On a new card copy only the ZIP's `wiiu` directory to the root. When upgrading, copy individual files into the existing directory. Replacing the whole directory can erase saved data.

| Files under `sd:/wiiu/apps/warpu/` | Aroma | HBL |
| --- | --- | --- |
| Executable | `warpu-rc3.5.1.wuhb` | `warpu-rc3.5.1.rpx` |
| Launcher card | Embedded | `icon.png` and `meta.xml` |
| Optional reference | `warpu.conf.example` | `warpu.conf.example` |

Both paths use the same `warpu.conf` and pairing identity. See [migration and rollback](migration.md) before importing an old Moonlight setup. Keep the ZIP's Desktop folder on your computer. It contains matching sources, license notices, [host setup](../server/README.md) and offline [test tools](../server/trial.md). The separate RC3.5 setup assistants still apply.

## Where did startup stop?

| Last visible step | What to check |
| --- | --- |
| No card in HBL | Check for an extra directory between `apps` and `warpu`, an unextracted ZIP, a WUHB in place of the RPX or an ELF-only loader. |
| HBL shows Loading file | Record launcher version and entry point. If Mii Maker already opens HBL, try that route. [Moonlight issue 11](https://github.com/GaryOderNichts/moonlight-wiiu/issues/11) reports a load failure through an older channel. It does not establish a network restriction. |
| Blank screen before Starting WarpU | The first visible frame needs working graphics and fonts. Note the launcher, console region and last visible screen. The exact point of failure is unknown. |
| Starting the Wii U network | WarpU has reached network initialization. It can wait for the OS before the local socket check runs. Record a persistent wait separately from a failed socket check. |
| Reading warpu.conf or SD setup incomplete | Check the card lock, available space, app directory and any previous pairing files. Back up both app folders before attempting recovery. |
| Socket unavailable | Click the right stick. Choose Wii U network and press X. Review the launch hint, then test the connection in System Settings if necessary. |
| Local check passed, empty computer list | The Wii U could open a socket and has an IPv4 address. Try the computer's IP with Y, then check Sunshine and the host firewall. See [Help](help.md). |

The footer describes how WarpU intends to return when you exit. WarpU uses the HBL channel and three regional Mii Maker title IDs as hints. Other launchers may reuse a title or provide a different ID. These hints do not identify installed software or prove the cause of an error.

![Network initialization on a simulated HBL path](boot-hbl.png)

![Network help on the same simulated path](help-launch-hbl.png)

## First console check

1. Cold boot. Check the card, launch, look at the version under About and run the local button test. If the startup screens pass quickly, that is normal.
2. With the official Ethernet adapter, check **Help → Wii U network**. Disconnect the cable, reconnect, wait for an address and press **X**. A previously assigned address can linger. Compare discovery with a manual IP.
3. Pair with Sunshine and stream Desktop. Use H.264 SDR, stereo, 854 × 480 at 60 FPS, 3500 kbps, 1392 bytes. Run the [motion trial](../server/trial.md) for 75 seconds. Check picture, stereo and game input. Keep the standard SDL audio and queue settings for this pass.
4. Press **L + R + Plus**, release and choose **Disconnect**. Save the profile with **Minus**. Press **HOME** at the WarpU menu. Check the expected return path. Relaunch twice and confirm there is no second pairing prompt. Inspect the new log files privately.
5. Record a separate result for each available environment. A successful Aroma run leaves HBL unverified. Report the build, launcher, last step and outcome. Omit IP addresses, names, credentials and pairing files.

## Rebuild

The [normal toolchain](../README.md#build-and-verify) produces both outputs with `make -j4 dist dist-hbl`. From a clean Git checkout, `make clean && make -j4 sd-zips` also creates two SD ZIPs with Python 3 and Git. Run this in the checkout, where the source snapshot is available. To rebuild from an extracted Desktop folder, use the two directory targets instead. The packager compares the RPX with the executable inside the WUHB, checks release metadata and uses an explicit list of SD files. Untracked keys, logs and earlier binaries in the staging directories are ignored. Verify each extracted kit with `sha256sum -c SHA256SUMS` or `shasum -a 256 -c SHA256SUMS`.
