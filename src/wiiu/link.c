// SPDX-License-Identifier: GPL-3.0-or-later
#include "wiiu.h"
#include "ip_platform.h"
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

// This test sends nothing, does not depend on DNS, and never guesses which
// launcher was used. A valid local socket says nothing about a particular PC.
enum wiiu_link wiiu_link_check(void)
{
    IpNetwork net = {0};
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return LINK_NO_SOCKET;
    struct sockaddr_in local = { .sin_family = AF_INET };
    int result = bind(fd, (struct sockaddr *)&local, sizeof local);
    close(fd);
    if (result != 0) return LINK_NO_SOCKET;
    if (!ip_platform_local(&net) || !net.local[0] || net.local[0] == 127 ||
        net.local[0] >= 224) return LINK_NO_IP;
    if (net.local[0] == 169 && net.local[1] == 254) return LINK_LOCAL_ONLY;
    return LINK_OK;
}
