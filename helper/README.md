# WarpU Setup · local companion for RC3.9

Start WarpU Setup on the **computer that will run your game**. Use a standard user account. Keep the helper and browser on that computer. The helper opens a temporary page on 127.0.0.1. A unique session key stays in the launching browser. Close the setup session from the last step. An idle session expires after 30 minutes. Relaunch the helper to reconnect.

The RC build is for testing. If your system cannot verify a downloaded program, stop and check its source. Use the manual setup guides if the OS blocks the helper. No third-party installer or license is bundled. Native installation, a real controller, audio output and a Wii U session still need testing on each physical host.

## Start here

1. **Check the computer.** Use a wired LAN where possible. If Sunshine is already installed or a host is active, Setup leaves it in place. If you have a portable copy or an installation outside the usual folders, skip installation. Back up your private Sunshine directory before making changes.
2. **Get Sunshine.** Review the version before confirming. Setup downloads from the official GitHub release into a new WarpU folder under Downloads. It verifies the size and SHA-256 digest before opening a package. A Windows installer may request OS approval. On a Mac, Setup mounts a read-only image, asks macOS to validate the app and copies it into Applications when writable. If Finder opens instead, drag Sunshine into Applications. Leave system protections enabled. Keep the downloaded files until setup succeeds, then delete them if desired.
3. **Configure Sunshine locally.** On the same computer, launch Sunshine and visit [its local settings](https://localhost:47990). Verify the local address. Choose your own login inside Sunshine. No login, pairing PIN or controller license belongs in WarpU Setup. Check that the host offers Desktop.
4. **Choose a controller.** In WarpU, start with Direct. On Windows 11 check the driver in Sunshine → Configuration → Input. A compatible existing ViGEmBus installation is a discontinued fallback. A separate license is required for the optional Virtual HID Driver. Windows 10 uses the older controller path. On a Mac, the optional Virtual HID Broker needs a separate machine license. Review and run **Install libvirtualhid.command** from its official disk image. The vendor script requests administrator access to install the signed service. Follow the [Mac permission and activation steps](../server/macos.md). If you prefer, connect a controller directly to the host.
5. **Preview a profile.** Choose the GPU that captures the active display. For the first session, you can leave Sunshine on Auto. The optional profile changes only the previewed keys. The Mac profile clears the Audio Sink setting to capture the system mix. If you selected a specific input deliberately, skip Apply. Windows profiles leave that choice untouched. Check screen, audio and local network permissions. See [Windows setup](../server/windows.md) or [Mac setup](../server/macos.md).
6. **Test during play.** Connect from WarpU to the computer address on your home LAN. Ignore unrelated VPN and virtual interfaces. Pair inside Sunshine. Stream Desktop, then check the virtual controller in Windows game controller properties or the Mac browser test. The status checks indicate a process, file, registry entry or reachable TCP port. Only a game or input test can confirm active forwarding. Check stereo and [run a timed motion trial](../server/trial.md).

**[Run WarpU Doctor](../docs/doctor-host.md)** from any step. It checks controller and sound settings in the default configuration without editing it. Stream Desktop, focus the Doctor tab and follow the button and stick prompts on a single controller. Confirm picture and stereo from the GamePad and save a local text report before leaving the page. The offline demo offers a simulated run, clearly marked DEMO.

## Apply, export and roll back

**Export** saves a new, non-secret profile fragment under Downloads. Use it as a reference for the Sunshine web UI. Keep your complete configuration. An exported fragment omits your apps, credentials and unrelated settings.

**Apply** works only for an existing, writable default `sunshine.conf`. Stop Sunshine first, including its Windows service. Setup checks for the running process and local TCP port 47990 before editing and again before publication. Close other editors until finished. Default locations are `%ProgramFiles%\Sunshine\config\` on Windows and `~/.config/sunshine/` on Mac. Protected folders, symlinks, duplicate target keys, complex multiline values, unavailable process checks or non-UTF-8 files can prevent direct editing. Use Export in these cases. No helper elevation is needed.

An actual change creates a uniquely named `sunshine.conf.warpu-*.bak` in the same folder and stages a complete replacement alongside it. Keep backups private. If setup is interrupted, verify the current file before restarting Sunshine. To roll back, stop Sunshine, save a private copy of the current file, restore the desired backup as `sunshine.conf`, then restart the host. Uninstall separate server and driver products with their own vendor tools. The helper adds no startup item.

## Pinned downloads

| Target | Official release | Package |
| --- | --- | --- |
| Windows 11 x64 | [Sunshine v2026.914.233613](https://github.com/SunshineStream/Sunshine/releases/tag/v2026.914.233613) | AMD64 MSI |
| Windows 10 x64, legacy compatibility only | [Sunshine v2025.924.154138](https://github.com/SunshineStream/Sunshine/releases/tag/v2025.924.154138) | AMD64 EXE |
| Windows 11 x64, optional paid driver | [libvirtualhid v2026.914.1218.10](https://github.com/LizardByte/libvirtualhid/releases/tag/v2026.914.1218.10) | AMD64 driver MSI |
| Apple silicon, macOS 15+ | [Sunshine v2026.1222.2918](https://github.com/SunshineStream/Sunshine/releases/tag/v2026.1222.2918) | arm64 preview DMG |
| Mac, optional licensed broker | [libvirtualhid v2026.1221.331.14](https://github.com/LizardByte/libvirtualhid/releases/tag/v2026.1221.331.14) | universal preview DMG |

[downloads.go](downloads.go) holds the exact filenames, lengths and SHA-256 digests. The release API and downloaded files agreed for these five assets on 23 December 2026. Pins preserve the documented behavior. Review newer releases and security notices before choosing a legacy build. Never expose a legacy host to the internet. To change a pin, recheck the official release, platform requirements, matching controller dependency, installer format, size and digest, verify the downloaded bytes independently and update the browser labels, profiles, docs and tests together.

## Build and verification

From this directory use Go 1.24 or newer. The helper uses only the Go standard library. The commands below produce standalone binaries without a platform signature or a macOS app wrapper. No installer is executed by the tests.

```sh
go test ./...
go vet ./...
CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -buildvcs=false -ldflags="-H windowsgui" -o WarpU-Setup.exe .
CGO_ENABLED=0 GOOS=darwin GOARCH=arm64 go build -trimpath -buildvcs=false -o WarpU-Setup .
```

On each actual OS test a fresh standard account, an existing installation, cancelled prompts, a blocked download, an offline launch, a read-only config, a running server, a backup and restore, and a real input press and release. On Mac also test a denied broker license or permission. On Windows confirm the driver and capture adapter chosen in Sunshine.

## Recreate both desktop bundles

From the repository root, use a temporary build directory and install [rsrc](https://github.com/akavel/rsrc) on the build machine to generate the Windows icon and asInvoker manifest. Add the Go binary directory to PATH. Use Go 1.27.5 to match this candidate. The Mac bundle has no Developer ID signature or notarization. Windows has no Authenticode signature.

```sh
go install github.com/akavel/rsrc@v0.10.2
python3 tools/build_setup.py ../setup-output
python3 tools/preview_setup.py ../setup-output/WarpU-Setup-Demo-RC3.9.html
python3 tests/helper/browser.py
python3 tests/helper/doctor.py
```

The optional browser tests require Playwright and Chromium. Set CHROMIUM to a local browser executable as needed. They exercise the real loopback handler and UI against a simulated host. The offline demo uses sample addresses, simulates installation and does not apply settings. It is safe to open on another device. On a real installation, click Finish or Close to end the local service. Closing the tab alone leaves the service idle for up to 30 minutes.
