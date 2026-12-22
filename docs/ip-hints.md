# IPv4 address suggestions

Check the IPv4 address on the computer running Sunshine before connecting. For example, if the Wii U uses `192.168.4.28` and your PC uses `192.168.4.73`, the editor can fill in `192.168.4` and leave the last number ready for `73`. The initial last number is an editable placeholder. The editor does not scan the network or check whether a host is online.

An asterisk marks a number you can finish yourself. A suggestion such as `10.0.*.*` supplies the first two numbers. The editor keeps the remaining numbers where possible and skips suggestions that would overwrite a number you entered.

| Source | Meaning |
| --- | --- |
| Wii U prefix | The first three numbers of the Wii U's private address. |
| Saved LAN | A saved address on the Wii U's subnet, according to its current mask. |
| Saved WAN | A saved public IPv4 address outside any known local subnet. |
| Saved | Another saved IPv4 address. A private address alone cannot establish that the PC is nearby. |
| Common | A shortcut for a private range beginning with `192.168`, `10`, or `172.16` through `172.31`. |

The list starts with the Wii U prefix when available, followed by saved hosts on the same subnet, other saved hosts and common prefixes. It omits duplicates and the current address. If a prefix would fill in a saved address exactly, the saved host takes its place. Public hosts come only from saved entries or your own input.

A missing or invalid subnet mask leaves the subnet unknown. The Wii U's private prefix can still save typing. The editor never infers a subnet from the first three numbers alone. For example, on a `/23` network an address ending in `.255` can belong to a PC. Shared carrier addresses (CGNAT) and link-local addresses have their own labels. The list excludes the Wii U itself, known network and broadcast addresses, loopback, multicast and reserved addresses.

Run `sh tests/ip_hints/run.sh` for the offline C11 tests with AddressSanitizer and UndefinedBehaviorSanitizer. These cover parsing, mask boundaries, prefixes, ranking and preservation of edited numbers. Reading the console's live network settings requires separate hardware testing.
