# WarpU Bonjour kit · RC3.2

This is the discovery library used by WarpU, extracted with the upstream GPL license and its native tests. It has no dependency on Moonlight, SDL, graphics, Steam or the Wii U SDK on a POSIX host. The optional WUT-specific nonblocking socket mode is selected with `__WIIU__`.

Compile `src/wiiu/{mdns,bonjour,pc_list,ip_hints}.c` with that directory on the include path. Keep a zeroed `static Bonjour` and `static PcList` per picker. Never copy a live socket. Read [the model](mdns.md) and [the transport](bonjour-adapter.md) before integrating. The caller supplies the interface address and mask in network byte order as four bytes, and a monotonic millisecond counter.

```c
#include "bonjour.h"
#include "pc_list.h"

static Bonjour search;
static PcList list;

bool begin_search(const IpNetwork *net, uint32_t now) {
    list = (PcList){0};
    return bonjour_open(&search, net, NULL, now);
}

bool update_search(uint32_t now, const PcSaved *profiles, int count) {
    bool changed = bonjour_poll(&search, now);
    pc_list_update(&list, profiles, count, search.hosts, search.count);
    return changed;
}

void leave_picker(void) {
    bonjour_close(&search);
}
```

Draw at least once after opening, including when opening fails, so saved rows are available. Poll until the search closes. Use explicit input to select a row. Check the advertised port before starting the game client. Copy any selected endpoint and close the socket. Keep the saved logical name. Calling `bonjour_open` with a local name instead of NULL asks only for its address. Discovery is unauthenticated. Pair separately.

On a Linux host with a C11 compiler and ASan/UBSan, run the following from the kit root.

```sh
for t in ip_hints mdns bonjour pc_list; do sh tests/$t/run.sh || exit 1; done
```

The packet tests are synthetic and the transport test redirects traffic to a loopback fixture. The kit includes no live network scan or external service. See the [WarpU fork](https://github.com/onesparecycle/moonlight-wiiu) for the project home. The accompanying checkout records the exact source revision.
