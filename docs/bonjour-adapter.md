# Bonjour socket adapter

The WarpU discovery transport uses one nonblocking IPv4 UDP socket owned by the menu thread. It sends a one-shot multicast DNS request from an ephemeral port to `224.0.0.251:5353`. A responder sends its reply directly to that port. This follows [RFC 6762 §5.1](https://www.rfc-editor.org/rfc/rfc6762#section-5.1) and [§6.7](https://www.rfc-editor.org/rfc/rfc6762#section-6.7). The adapter needs no background thread or listener on port 5353.

## Lifecycle

Store a zero-initialized `Bonjour` instance statically or on the heap. It owns the DNS model, packet buffer and candidate lists. Avoid copying a live session. Call after the socket runtime is ready.

- Call `bonjour_open(&search, &net, NULL, now_ms)` to browse Sunshine or pass an explicit `.local` name instead of NULL for an A lookup. The network snapshot is in display byte order. Opening discards the previous results and sends the first question.
- Poll with `bonjour_poll(&search, now_ms)` every menu frame. A true return indicates a visible change or completion. Use a monotonic 32-bit millisecond clock. The window tolerates a counter wrap.
- A poll reads at most four packets. Retries occur at one and two seconds and can ask for incomplete service records. A late frame skips missed rounds. The next poll at or after 2.5 seconds closes the socket. Empty results at timeout are a normal outcome. A setup or I/O error sets `failed`.
- Read up to `count` entries in `hosts`. The endpoint address has four bytes in display order. Service ports use host byte order. Direct A results have port zero. A name can resolve to multiple addresses. Preserve the chosen name separately from the numeric address used for a session.
- Call `bonjour_close(&search)` on selection, cancellation, navigation away or app shutdown. It retains results and can be called again. Close before streaming and before network shutdown. Refresh by opening a new search.

## Local policy

The active route selects the outgoing interface. Responses must come from UDP 5353, match the query transaction and pass the DNS parser. Both source and advertised address must be private or link-local IPv4. A valid local mask restricts them to the console's subnet. Known self, network and broadcast addresses are excluded. Without a usable mask, an advertised IP must also have sent a valid response in this window. A proxy response from a different address can consequently be omitted.

The list coalesces identical IPv4 and port pairs. Discovery is a local hint and does not authenticate a computer. Use the normal host confirmation and pairing flow. There is no subnet sweep, external DNS fallback or discovery log. IPv6-only hosts and responders that do not support legacy unicast replies require another connection method.

## Checks

From the repository root run `sh tests/bonjour/run.sh`. The native test sends UDP only on loopback. It verifies the multicast destination before redirecting the datagram and supplies simulated source tuples to the production receive path. It covers direct names, compressed service records, duplicate and goodbye messages, malformed or oversized datagrams, source and address filtering, ambiguous names, delayed frames, wraparound, cancellation, reopening and socket errors.

On Wii U, verify the official Ethernet adapter and Wi-Fi independently with the host and console on the same local link. Try opening the picker several times, unplugging the cable, canceling, and selecting a remembered computer after its DHCP address changes. Compare the displayed address with the actual host. If discovery is empty, confirm that the host advertises Sunshine and that the network permits multicast. Keep manual IPv4 entry available.
