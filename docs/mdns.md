# WarpU mDNS and service discovery

The portable C11 model in `src/wiiu/mdns.c` handles Sunshine's GameStream service and explicit local IPv4 lookups. The [Sunshine service type](https://docs.lizardbyte.dev/projects/sunshine/master/common_8h_source.html) is `_nvstream._tcp`. WarpU browses `_nvstream._tcp.local.`. A computer qualifies only after the following three records agree.

| Record | Purpose | Example |
| --- | --- | --- |
| PTR | Names the service instance on this link | Den PC.1 |
| SRV | Supplies that instance's DNS host and service port | den-pc.local, 47989 |
| A | Maps the target host to an IPv4 address | 192.168.41.33 |

The service label can contain spaces, literal dots and printable UTF-8. It stays separate from the DNS host. The lookup is case-insensitive for ASCII letters. For direct lookup, `den-pc.local` and `den-pc.local.` request the same A record. Resolving a name alone provides no evidence that a specific service is running.

## Use from another C application

Compile `mdns.c` with its header. There is no dependency on WUT, sockets, a clock, threads or dynamic allocation. Keep one `Mdns` in static storage or on the heap per concurrent search. Reset it on each new search or network change.

1. Call `mdns_start(&state, NULL, id)` to browse or pass a validated local host in place of NULL. A nonzero transaction ID is convenient for a legacy unicast reply to an ephemeral UDP port. The response ID must match exactly.
2. Call `mdns_query(&state, round, packet, capacity)` with round zero to get the first datagram. Supply a 1200-byte buffer. The return value is the exact number of bytes to send. Zero indicates an inactive request or insufficient space. On later rounds a browse can also request missing SRV or A records.
3. Check source address, interface and port in your transport. Feed each complete response through `mdns_feed`. It validates the packet before committing any changes. A true return means the packet was accepted. An accepted packet can be unrelated, incomplete, duplicate, or a goodbye.
4. Call `mdns_results(&state, out, capacity)` to obtain the current set of endpoints. Each host string omits the final dot. IPv4 bytes are in display order. Ports are in host byte order. Direct lookups return an empty service label and port zero. Apply a local network and supported-port policy before presenting results.
5. Close the transport after the short query window, on cancellation and before streaming. Discovery supplies candidate destinations. The application must still check host identity and pairing before granting access.

The model accepts records split across datagrams or in a different order. It retains up to 16 service instances and 32 A records over one short search window. Zero TTL withdraws the corresponding record immediately. Positive TTLs last until a new search resets the model. There is no persistent cache, long-running multicast listener or cache-flush timer. Exact duplicate endpoints are merged. A multihomed service may yield several IPv4 candidates. Multiple aliases can share an IP and the transport can collapse them further.

## Limits and checks

Only direct A records and DNS-SD PTR → SRV → A chains with ASCII local target hosts are supported. IPv6, CNAME chains, TXT parsing, unicast DNS forwarding, service publication and host authentication are outside this model. The parser bounds datagrams at 9000 bytes, questions at 64, resource records at 128 and backwards pointer hops at 32 per name. It rejects truncated responses and invalid compression in the names it consumes.

Run `sh tests/mdns/run.sh` with a C11 compiler and ASan/UBSan. The tests use synthetic datagrams only. They exercise exact query bytes, mixed case, same-host aliases, split and compressed replies, embedded dots, multiple interfaces, TTL withdrawals, unsupported ports, partial packets, malformed names, invalid UTF-8 and changes to each byte of a complete reply. Live multicast delivery requires a separate console test.

See [RFC 6762 §§5.1 and 6.7](https://www.rfc-editor.org/rfc/rfc6762.html#section-5.1) for one-shot multicast DNS, [RFC 6763 §4](https://www.rfc-editor.org/rfc/rfc6763.html#section-4) for service enumeration and [§12](https://www.rfc-editor.org/rfc/rfc6763.html#section-12) for additional records.
