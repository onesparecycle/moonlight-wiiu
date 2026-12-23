# Games across computers

**Home → Games** opens your Sunshine shelf. Tap the button or click the left stick (L3). If you are new to WarpU, first select a computer and pair with Sunshine. Save the profile on Home with Minus so its shortcuts still work after reboot.

![Games as rendered by the host UI test with synthetic titles and hosts](shelf.png)

## Pin and play

1. On a paired, idle host, open **Apps** with X. Highlight a game and press Y. You can also tap the Pin button in the footer. This keeps the default launch title in your profile intact.
2. Go back with B. Choose **Games**. Highlight a card and press A to check its computer, verify the app and play or resume. A tap on a card selects it. Only an explicit launch starts a connection.
3. For an asleep PC with Wake-on-LAN configured, press **ZL** on the card. WarpU sends one wake packet using the previously learned MAC address. It waits four seconds before each of up to three connection attempts. Each attempt also takes time for name lookup and host contact. Press B to cancel. A PC that takes longer to boot can be reached with A later.
4. To keep a game running, open Quick controls with L + R + Plus, release, choose **Disconnect**. Games launched from the shelf ignore automatic quit-on-disconnect. An explicit, confirmed host quit still works.

| Input | Effect |
| --- | --- |
| D-pad, L/R | Browse cards and pages of six. |
| X or tap a tab | Cycle through All games, Pinned and Recent. |
| Y | Pin or unpin. Played games remain in Recent when unpinned. |
| Minus, then X | Forget the selected card, including its pin. The game and pairing on the computer stay untouched. B cancels. |
| B | Cancel a pending wake action or return Home. |

## What the status means

Only the currently connected, paired host with a matching Sunshine identifier can show **Paired** or **Running**. Other cards describe local history. WarpU does not poll every PC in the background. Selecting another host applies its profile in memory. To change the startup default deliberately, use Minus **on Home**.

A shortcut is tied to a logical address, the named profile if any, the host identifier, app ID, app name and launch route. Renaming a game, reinstalling Sunshine, replacing a computer, changing the profile or reusing an address may require removing and pinning the game again. A different active app blocks the shortcut. Close it on the computer or go to Home to resume it. A shortcut cannot pair or replace a missing host. The host identifier is a consistency check, not a credential.

For a **Switch** shortcut, pin a valid Sunshine entry named `Switch - Game Name` from Apps, or play it from the Switch library and pin it from Recent. These shortcuts request DSU. Motion follows the setting when the shortcut is captured. Use the [Switch library](../server/switch.md) to start with a different temporary motion setting. An ordinary play through Home uses that profile's route. Steam Remote Play has its own startup flow and is outside this shelf.

## Local history

The shelf holds 24 cards across hosts, including up to 12 pins. A full shelf evicts the oldest unpinned card. WarpU remembers successful starts after stream teardown, keeping shelf writes out of gameplay. Generic Resume can lack a reliable app title, in which case it adds no card. A card for an unsaved profile cannot connect after reboot until you add the matching host again.

Keep `runtime/games-0.bin` and `runtime/games-1.bin` private. They store names, local addresses, host identifiers and app metadata. Saves alternate between two checksummed revisions so an interrupted write leaves a previous complete copy. Removing a card from the shelf can leave it in the older revision. For full erasure, close WarpU and remove both files from the app's runtime directory. A failed SD write leaves changes in memory for the session.

Artwork uses the existing local `artwork/<app-id>.png` convention. IDs reused across hosts can share a picture. The displayed host and fresh app checks distinguish them.

## Test on a console

Pin one title from each of two PCs, restart, launch both and verify the host and game. Check Wake and B during the wait, a longer PC boot, a renamed title, a different active app, a revoked pairing and a Switch entry. Save and reload a profile to confirm its Desktop selection survived. Verify that disconnected short sessions and repeated visits to Games do not leak input or leave a stale launch armed.
