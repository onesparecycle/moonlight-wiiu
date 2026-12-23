# Moving to WarpU RC3.5.1

**Back up both app folders privately before launching.** A copy of the pairing files can grant access to the host. Keep the SD backup, configuration, logs and runtime files out of public reports and repositories.

## Upgrade from WarpU RC3.2, RC3.2.1, RC3.3, RC3.4 or RC3.5

Exit the app and back up `sd:/wiiu/apps/warpu/`. Use the [package for your launcher](launchers.md). Move older WarpU executables outside the scanned app folders to avoid duplicate icons. Copy files individually to preserve existing folders. Keep `warpu.conf`, `keys/`, artwork and runtime records in place. The update only ships an example configuration. These releases use the same storage layout. A normal Sunshine profile can open the new Switch library. Leave existing Desktop and DSU profiles in place.

## Upgrade from Moonlight

1. Close the app. Leave the original `sd:/wiiu/apps/moonlight/` folder intact.
2. Install the [matching launcher files](launchers.md) and `warpu.conf.example` under `sd:/wiiu/apps/warpu/`. Leave the example under its original name. If you want to keep the old Sunshine pairing, let WarpU create `keys/` on first launch.
3. Launch WarpU on a writable card. Check the host, profile and stream settings. Try the paired host before entering a new PIN. A host that revoked the old pairing will require a new PIN.
4. Save once and relaunch. Check that the selected profile persisted in `warpu.conf`. The previous save becomes `warpu.conf.bak`. New logs and caches stay under `warpu/`. The original installation remains available for rollback.

### What gets copied

All paths in the left column are relative to the old Moonlight folder. Destinations are relative to the WarpU folder.

| Source | Destination | Conditions |
| --- | --- | --- |
| `moonlight-ng.conf` | `warpu.conf` | Neither a current config nor its backup exists. The file must contain 1–131072 bytes and no NUL bytes. Existing parser rules still apply. |
| `moonlight-ng.conf.bak` | `warpu.conf.bak` | Same conditions, only if the old primary is missing. Backup recovery warns and disables autostream. |
| `keys/client.pem`, `keys/key.pem`, `keys/uniqueid.dat` | `keys/` | The destination directory is absent. WarpU verifies the certificate and private key match and checks the 16-digit hexadecimal ID. It publishes the complete set in one directory rename. |
| `runtime/wake-hosts.bin` | `runtime/wake-hosts.bin` | Optional. The destination is absent and the file has the expected WOL1 header and size. WarpU checks records before use. |

A manually installed `warpu.conf` still allows a Sunshine key import. An existing `keys/` directory, even an empty or incomplete one, stays untouched by migration. WarpU can create a **new** Sunshine identity in an empty directory during normal startup. If you want to reuse an existing pairing, install the complete matching set before opening WarpU or let migration create the directory.

After processing a legacy folder, WarpU writes `migration-v1.done` in the new folder. It prevents removed files from reappearing on later launches. On a read-only card with the necessary WarpU files already present, the app can start without writing the marker. It may repeat the checks until it can save the marker. A new install without the old folder simply uses WarpU defaults.

## Steam and artwork

- **Steam**. After Sunshine migration, copy only the pairing records you still use from the old `keys/` folder to WarpU's `keys/` folder. Each file is named `steam-<host-IPv4>.bin`. Keep the exact name and never overwrite an existing record. Use [Steam pairing](steam.md) to create a fresh record if you cannot confirm the intended host or the file is missing.
- **Artwork**. Copy selected `artwork/<numeric-app-id>.png` files to `sd:/wiiu/apps/warpu/artwork/`. Skip any existing destination. Square PNGs up to 1024 × 1024 work best. Check IDs when two hosts share a library.
- Leave old executables, logs, pairing history and unrelated files in place. WarpU builds its own history from confirmed host responses.

## Recovering an interrupted upgrade

If **Migration incomplete** appears, stop the app and back up the card. Check free space and write protection. Inspect the old config and all three Sunshine files. Look for an incomplete `keys.import/`, `warpu.conf.import` or `runtime/wake-hosts.bin.import` under WarpU. Move any leftover staging files into a private backup before retrying. Never merge partial key directories.

To recover manually, work with the app closed. Preserve any existing WarpU folder as a separate backup. Create a clean `warpu/` folder, install the WUHB, then copy one trusted configuration as `warpu.conf` and all three Sunshine files from **one** known-good backup into `keys/`. To start fresh without importing anything, move the legacy folder outside `wiiu/apps/` before launching a clean install. Re-pair only if needed. To roll back, relaunch the original app with its untouched folder.

## Verification

Run `sh tests/storage/run.sh` with the host build of mbedTLS 2.28.x used by the pairing tests. The suite creates disposable identities, checks imported files against their originals and exercises mismatches, partial credentials, read-only data, backup recovery, stale staging files, malformed files and repeat launches. Console checks still require physical hardware. Use a spare card, confirm the original files remain byte-for-byte identical, test wake and streaming, then launch twice and verify a deleted optional cache stays deleted until a new connection.
