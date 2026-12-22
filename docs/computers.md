# Picking a computer in WarpU

On first launch with no configured address, **Computers** opens automatically. On Home press **Up** or tap **Computers**. A configured Sunshine host still goes straight to its status check. Open the list again to find another one.

| Control | Result |
| --- | --- |
| Up / Down, stylus | Move the highlight. A tap on a row never connects on its own. |
| Left / Right or L / R | Change pages of four. Saved profiles come first. |
| A or Connect | Check the selected Sunshine computer, or start a saved Steam profile. Pairing remains separate. |
| X or Refresh | Start another 2.5-second browse. Useful after turning on the computer. |
| ZL or Wake | Send one local wake packet for a known MAC on a saved row. Confirm wake on the host. |
| Y or Manual | Add a Sunshine computer with the wheel editor. X opens the keyboard, R adds `.local`. |
| B | Leave the list. While looking up a name, B cancels that lookup. |
| Minus on Home | Save profiles and the selected default to `warpu.conf`. |

On Home, Y edits the current slot. In Computers, Y adds a slot or reuses a matching Sunshine profile. A new computer cannot overwrite one of the eight slots when the list is full. Selecting a matching IP leaves an existing numeric profile numeric. Enter its DNS name as a separate profile if you want to follow DHCP changes.

## How to read the list

- **Nearby** means a Sunshine announcement matched a local IPv4 address during the latest search. The displayed address matters. Two different computers can advertise the same friendly name. A saved profile remains available if there is no announcement.
- **Paired before** remembers a previous successful status or pairing response. Only the current host can confirm **Paired**. Neither an advertisement nor this history grants access. The last 16 logical names can be stored in `runtime/paired-hosts.bin`. Remove that file with the app closed to clear the hints.
- **Custom port** indicates a service outside the supported Sunshine defaults. The picker refuses it. This client expects HTTP 47989 and HTTPS 47984. Steam discovery and pairing use a separate path.

WarpU queries only `_nvstream._tcp.local.` and the records needed to complete the service. It sends no subnet sweep. The list merges aliases and multiple interfaces by DNS host or IPv4, while preserving separately configured profiles. When both interfaces qualify, it favors the standard service port and then the lower IPv4 address. A manual numeric address pins an interface. The socket closes on timeout, selection, leaving the page or shutdown. An idle picker older than ten seconds resolves the name again before connecting.

A selected address is used once for the current host check and retained for that session, including DSU. WarpU keeps the logical name for future connections and Wake. Subsequent `.local` connections ask for the current address. Typing a name sends no packets. A failed local lookup returns to Home without using external DNS. Ordinary DNS names use the existing resolver when connecting. Set `auto_discover = false` to skip automatic browsing. X still searches, and connecting to a specified `.local` name still needs mDNS.

## Verification on a trusted LAN

1. Use the official Ethernet adapter. Test a Windows 10/11 host and a Mac separately. Put each on the same local link as the Wii U. Check Sunshine is running, both devices have IPv4 and the network permits multicast. A Wi-Fi guest network can isolate clients even when they share an SSID.
2. On a Mac, `dns-sd -B _nvstream._tcp local.` can check for announcements from either host. For a known name, try `dns-sd -G v4 studio.local` with that computer's actual local name. Stop each command with Control-C. Publishing a host name and publishing the streaming service are separate capabilities.
3. With no saved profile, verify a cold start, a refresh, a tap without connection and a deliberate A press. Verify pairing, save and relaunch. Check B during lookup. Change the PC's DHCP lease and verify the saved name still works. If multicast or legacy unicast replies are unavailable, try manual IPv4.
4. Test two PCs, an asleep PC and a host with both Ethernet and Wi-Fi. Check the shown IP before entering a PIN. Confirm a sleeping PC can be woken if configured for [Wake on LAN](wake.md). Disable browsing and confirm a saved numeric address still works.
5. Follow the [wired motion test](hardware.md). Compare log windows with discovery enabled and disabled. Keep keys, runtime files, personal host names and raw diagnostics private.

The [DNS model](mdns.md) and [socket adapter](bonjour-adapter.md) are separable. The implementation currently targets local private or link-local IPv4 networks. IPv6-only networks, cross-subnet relays, CNAME chains and multicast-only responders can require manual configuration or a different network.

## Reusing discovery

Run `sh tools/export-bonjour.sh` from the full Git checkout to export the portable model, transport, host list and their tests. See [the standalone example](bonjour-kit.md).
