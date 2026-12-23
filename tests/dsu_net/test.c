// SPDX-License-Identifier: GPL-3.0-or-later
// Native POSIX integration test. Only use ephemeral UDP ports on loopback.
#include <arpa/inet.h>
#include <assert.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static struct sockaddr_in local;
static int bind_local(int fd, const struct sockaddr *address, socklen_t len)
{
  assert(len == sizeof(local));
  memcpy(&local, address, len);
  assert(local.sin_port == htons(26760));
  local.sin_port = 0;
  local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int rc = bind(fd, (struct sockaddr *)&local, len);
  if (!rc) assert(getsockname(fd, (struct sockaddr *)&local, &len) == 0);
  return rc;
}

// The production parser and gate stay intact. Bind on loopback in this
// translation unit, then substitute the simulated host only after an IP test.
#define bind bind_local
#include "dsu_server.c"
#undef bind

static int rejected, reports, leases, expired, stale, motor_probes = -1;
void metrics_event(const char *event, int value)
{
  if (!strcmp(event, "dsu_motor_probes")) motor_probes = value;
  if (!strcmp(event, "dsu_rejected")) rejected = value;
  if (!strcmp(event, "dsu_reports")) reports = value;
  if (!strcmp(event, "dsu_subscribed")) leases += value;
  if (!strcmp(event, "dsu_expired")) expired += value;
  if (!strcmp(event, "dsu_stale")) stale += value;
  if (!strcmp(event, "dsu_io_errors")) assert(value == 0);
}

// Test vectors generated independently with zlib.crc32 and client ID 123.
static const uint8_t version[20] = {
  'D','S','U','C',233,3,4,0,254,230,58,252,123,0,0,0,0,0,16,0
};
static const uint8_t port[25] = {
  'D','S','U','C',233,3,9,0,254,100,247,78,123,0,0,0,1,0,16,0,1,0,0,0,0
};
static const uint8_t request[28] = {
  'D','S','U','C',233,3,12,0,52,107,238,146,123,0,0,0,2,0,16,0,0,0,0,0,0,0,0,0
};

static const uint8_t probes[4][28] = {
  {68,83,85,67,233,3,12,0,100,210,24,198,123,0,0,0,1,0,17,0,1,0,0,0,0,0,0,0},
  {68,83,85,67,233,3,12,0,208,217,111,96,123,0,0,0,1,0,17,0,1,1,0,0,0,0,0,0},
  {68,83,85,67,233,3,12,0,77,195,135,81,123,0,0,0,1,0,17,0,1,2,0,0,0,0,0,0},
  {68,83,85,67,233,3,12,0,249,200,240,247,123,0,0,0,1,0,17,0,1,3,0,0,0,0,0,0},
};
static const uint8_t motor_command[30] = {68,83,85,67,233,3,14,0,229,207,205,160,123,0,0,0,2,0,17,0,1,0,0,0,0,0,0,0,0,255};

static void send_request(int fd, const void *buf, size_t n)
{
  assert(sendto(fd, buf, n, 0, (struct sockaddr *)&local, sizeof(local)) == (ssize_t)n);
  struct pollfd p = { .fd = session.fd, .events = POLLIN };
  assert(poll(&p, 1, 200) == 1);
}

static void expect(int fd, int size, int seq, bool active)
{
  struct pollfd p = { .fd = fd, .events = POLLIN };
  assert(poll(&p, 1, size ? 200 : 5) == !!size);
  if (!size) return;
  uint8_t packet[128];
  assert(recv(fd, packet, sizeof(packet), 0) == size);
  assert(!memcmp(packet, "DSUS", 4));
  if (size == 100) {
    assert(packet[32] == seq && packet[36] == (active ? 2 : 0));
    assert(packet[40] == (active ? 240 : 128) && packet[41] == 128);
    assert(packet[56] == active);
    if (!active)
      for (int i = 76; i < 100; ++i) assert(!packet[i]);
  }
}

int main(void)
{
  alarm(5); // Fail on a blocking receive.
  assert(dsu_status() == DSU_INACTIVE);
  const char *invalid[] = {
    NULL, "", "localhost", "127.0.0.1", "169.254.1.1", "0.0.0.0", "224.1.1.1",
    "9.255.255.255", "11.1.1.1", "172.15.255.1", "172.32.0.1", "192.169.0.1",
    "10.1", "010.0.0.1", "10.00.1.1", "10.1.0.1 ", "10.1.1.1:123", "10.1.1.256",
    "10.-1.0.1", "10..1.1", "::ffff:192.168.1.1"
  };
  for (size_t i = 0; i < sizeof(invalid)/sizeof(*invalid); ++i)
    assert(!dsu_open(invalid[i]) && session.fd == -1);
  assert(dsu_status() == DSU_INACTIVE);
  struct in_addr addr;
  assert(private_address("10.2.3.4", &addr) && ntohl(addr.s_addr) == 0x0a020304);
  assert(private_address("172.16.0.1", &addr) && ntohl(addr.s_addr) == 0xac100001);
  assert(private_address("172.31.255.254", &addr) && ntohl(addr.s_addr) == 0xac1ffffe);
  assert(dsu_open("192.168.1.2"));
  assert(!dsu_open("10.0.0.1"));
  assert(dsu_status() == DSU_WAITING);
  assert(fcntl(session.fd, F_GETFL) & O_NONBLOCK);
  int a = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  int b = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  assert(a >= 0 && b >= 0);
  DsuSample sample = { .buttons = 2, .lx = 240, .ly = 128, .rx = 128, .ry = 128,
                       .touching = true, .gyro = {1,2,3} };
  send_request(a, request, sizeof(request));
  dsu_tick(&sample, 0);
  expect(a, 0, 0, false);  // Wrong host even with correct packet
  assert(!leases && dsu_status() == DSU_WAITING);
  session.peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  uint8_t truncated[200] = {0};
  memcpy(truncated, request, sizeof(request));
  send_request(a, truncated, sizeof(truncated));
  send_request(a, version, sizeof(version));
  send_request(a, port, sizeof(port));
  send_request(a, request, sizeof(request)-1);
  send_request(a, request, sizeof(request));
  dsu_tick(NULL, 5000); // First four only
  expect(a, 22, 0, false);
  expect(a, 32, 0, false);
  expect(a, 0, 0, false);
  assert(!leases && dsu_status() == DSU_WAITING);
  dsu_tick(NULL, 10000);
  expect(a, 100, 1, true);
  assert(leases == 1 && dsu_status() == DSU_SUBSCRIBED);
  send_request(b, request, sizeof(request));
  dsu_tick(&sample, 20000);
  expect(a, 100, 2, true);
  expect(b, 0, 0, false);  // Can't steal a live port
  dsu_tick(NULL, 30000);
  expect(a, 0, 0, false);
  dsu_tick(NULL, 70000);
  expect(a, 100, 3, true);  // 50 ms refresh
  dsu_tick(NULL, 120000);
  expect(a, 100, 4, false); // 100 ms old, clear all controls
  assert(stale == 1 && dsu_status() == DSU_SUBSCRIBED);
  send_request(a, request, sizeof(request));
  send_request(a, request, sizeof(request));
  dsu_tick(&sample, 4000000);
  expect(a, 100, 5, true);
  expect(a, 0, 0, false); // Coalesce duplicate renewals
  send_request(b, request, sizeof(request));
  dsu_tick(&sample, 8999999);
  expect(a, 100, 6, true);
  expect(b, 0, 0, false);
  send_request(b, request, sizeof(request));
  dsu_tick(&sample, 9000000);
  expect(b, 100, 7, true);
  assert(leases == 2 && expired == 1 && dsu_status() == DSU_SUBSCRIBED);
  dsu_close(9001000);
  assert(dsu_status() == DSU_INACTIVE);
  expect(b, 100, 8, false);
  expect(a, 0, 0, false);
  assert(reports == 8 && rejected == 5);
  dsu_close(9002000);
  dsu_tick(&sample, 9003000);
  assert(session.fd == -1);
  assert(dsu_open("10.2.3.4"));
  assert(dsu_status() == DSU_WAITING);
  session.peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  send_request(a, request, sizeof(request));
  dsu_tick(NULL, 0);
  expect(a, 100, 1, false); // No stale session data
  dsu_tick(NULL, 4999999);
  expect(a, 100, 2, false);
  assert(dsu_status() == DSU_SUBSCRIBED);
  dsu_tick(NULL, 5000000);
  assert(dsu_status() == DSU_WAITING);
  send_request(b, request, sizeof(request));
  dsu_tick(NULL, 5000001);
  expect(b, 100, 3, false);
  assert(dsu_status() == DSU_SUBSCRIBED);
  dsu_close(10000001);
  assert(dsu_status() == DSU_INACTIVE);
  expect(b, 0, 0, false);
  expect(a, 0, 0, false);   // Don't contact an expired client
  // An emulator may ask about all motor slots. Ignore the queries without
  // sending capability replies, opening/renewing a lease, or hiding bad input.
  assert(dsu_open("10.2.3.4"));
  send_request(a, probes[0], sizeof probes[0]);
  dsu_tick(NULL, 0); // Wrong source
  session.peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  for (int i=0; i<4; ++i) send_request(a, probes[i], sizeof probes[i]);
  dsu_tick(NULL, 1000);
  assert(dsu_status() == DSU_WAITING);
  expect(a, 0, 0, false);
  send_request(a, request, sizeof request);
  dsu_tick(NULL, 2000);
  expect(a, 100, 1, false);
  send_request(a, probes[0], sizeof probes[0]);
  send_request(b, motor_command, sizeof motor_command);
  send_request(b, probes[0], sizeof probes[0]-1);
  dsu_tick(NULL, 4000000);
  expect(a, 100, 2, false); // Only the ordinary keepalive
  expect(a, 0, 0, false);
  expect(b, 0, 0, false);
  dsu_tick(NULL, 5002000);
  assert(dsu_status() == DSU_WAITING);
  dsu_close(5003000);
  assert(motor_probes == 5 && rejected == 3 && reports == 2);
  assert(dsu_open("10.2.3.4"));
  dsu_close(0);
  assert(motor_probes == 0 && rejected == 0);
  close(a);
  close(b);
  puts("PASS DSU UDP loopback, RFC1918 gate, bounded work, single port, expiry, stale release, reconnect, motor probe isolation");
  return 0;
}
