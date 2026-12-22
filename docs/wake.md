# Wake on LAN

After a successful status check, WarpU remembers a valid MAC address reported by the host for the exact address used to connect. Connect once while the host is awake. On Home or a selected profile in Computers, tap **Wake** or press **ZL** to send a wake packet. A sent message confirms that the packet was handed to the network stack; it does not confirm that the host woke up. Connect separately after the host starts.

The packet is an IPv4 limited broadcast to UDP port 9. It remains on the local link and is not sent automatically. Wake requires host firmware, network adapter and operating system support, and a network that permits local broadcasts. Wi-Fi clients or access points may block it. Hostnames and IP addresses are distinct keys, as are differently spelled hostnames; connect once using the same address you will use later.

Records are kept at `sd:/wiiu/apps/warpu/runtime/wake-hosts.bin`, with up to 16 addresses. Delete this file to forget all remembered hosts. The file is created with private permissions where the filesystem supports them; FAT storage may not enforce Unix permissions. Hostnames and MAC addresses are local network identifiers. The runtime directory is ignored by Git and these records are not logged.

Run `bash tests/wake/run.sh` for the host test. It mocks socket calls and sends no network traffic. Verify wake support, local broadcast delivery and hardware behavior separately on the Wii U and the intended network.
