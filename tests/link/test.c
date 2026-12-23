// SPDX-License-Identifier: GPL-3.0-or-later
#include "wiiu.h"
#include "ip_platform.h"
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <assert.h>
#include <stdio.h>
static int opened, closed, fail;
static IpNetwork mock;
bool ip_platform_local(IpNetwork *net) { *net=mock; return mock.local[0] != 0; }
static int udp_socket(int domain, int type, int protocol) {
    assert(domain==AF_INET && type==SOCK_DGRAM && protocol==IPPROTO_UDP);
    if (fail==1) return -1;
    opened++;
    return socket(domain,type,protocol);
}
static int udp_bind(int fd, const struct sockaddr *address, socklen_t len) {
    assert(!((const struct sockaddr_in *)address)->sin_addr.s_addr && !((const struct sockaddr_in *)address)->sin_port);
    return fail==2 ? -1 : bind(fd,address,len);
}
static int udp_close(int fd) { closed++; return close(fd); }
#define socket udp_socket
#define bind udp_bind
#define close udp_close
#include "link.c"
int main(void) {
    assert(wiiu_link_check()==LINK_NO_IP);
    mock=(IpNetwork){{169,254,1,1},{0}};
    assert(wiiu_link_check()==LINK_LOCAL_ONLY);
    mock.local[0]=127;
    assert(wiiu_link_check()==LINK_NO_IP);
    mock.local[0]=10;
    assert(wiiu_link_check()==LINK_OK);
    fail=1;
    assert(wiiu_link_check()==LINK_NO_SOCKET);
    fail=2;
    assert(wiiu_link_check()==LINK_NO_SOCKET);
    assert(opened==5 && closed==opened);
    puts("Network preflight passed local bind, failure paths and descriptor cleanup");
}
