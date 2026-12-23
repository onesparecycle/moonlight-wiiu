// SPDX-License-Identifier: GPL-3.0-or-later
#include "dsu_server.h"
#include "metrics.h"

#include <arpa/inet.h>
#include <errno.h>
#include <limits.h>
#include <netinet/in.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <unistd.h>
#ifndef __WIIU__
#include <fcntl.h>
#endif

enum {
  DSU_UDP_PORT = 26760,
  MAX_REQUESTS_PER_TICK = 4,
  LEASE_US = 5000000,
  STALE_US = 100000,
  KEEPALIVE_US = 50000,
};

static const DsuSample neutral = { .lx = 128, .ly = 128, .rx = 128, .ry = 128 };

typedef struct {
  int fd;
  struct sockaddr_in peer; // Configured IPv4, plus leased port or zero.
  uint64_t renewed_us, sampled_us, report_us;
  DsuSample last;
  bool fresh;
  uint32_t sequence;
  unsigned rejected, failed, sent, motor_probes;
} DsuSession;

static DsuSession session = { .fd = -1 };

// Publish only the lease state. The renderer never touches the worker's
// peer, socket or 64-bit timestamps. No other data rides this atomic.
static atomic_int published_status = DSU_INACTIVE;

enum DsuStatus dsu_status(void)
{
  return atomic_load_explicit(&published_status, memory_order_relaxed);
}

// Avoid differing inet_aton interpretations of octal, abbreviated, or numeric
// hostnames. Accept exactly the canonical dotted decimal RFC1918 addresses.
static bool private_address(const char *s, struct in_addr *out)
{
  if (!s) return false;
  uint32_t ip = 0;
  for (int i = 0; i < 4; ++i) {
    if (*s < '0' || *s > '9') return false;
    const char *first = s;
    unsigned n = 0;
    do {
      n = n * 10 + (*s++ - '0');
      if (n > 255 || (s - first > 1 && *first == '0')) return false;
    } while (*s >= '0' && *s <= '9');
    ip = (ip << 8) | n;
    if (*s != (i == 3 ? '\0' : '.')) return false;
    if (i != 3) ++s;
  }
  if ((ip >> 24) != 10 &&
      (ip & 0xfff00000u) != 0xac100000u &&
      (ip >> 16) != 0xc0a8u)
    return false;
  out->s_addr = htonl(ip);
  return true;
}

static bool nonblocking(int fd)
{
#ifdef __WIIU__
  int enabled = 1;
  return setsockopt(fd, SOL_SOCKET, SO_NONBLOCK, &enabled, sizeof(enabled)) == 0;
#else
  int flags = fcntl(fd, F_GETFL);
  return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

bool dsu_open(const char *ipv4)
{
  if (session.fd >= 0) return false;
  struct sockaddr_in peer = { .sin_family = AF_INET };
  if (!private_address(ipv4, &peer.sin_addr)) {
    metrics_event("dsu_invalid_host", 1);
    return false;
  }
  struct sockaddr_in local = { .sin_family = AF_INET, .sin_port = htons(DSU_UDP_PORT) };
  int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (fd < 0 || !nonblocking(fd) ||
      bind(fd, (const struct sockaddr *)&local, sizeof(local)) < 0) {
    metrics_event("dsu_open_error", errno);
    if (fd >= 0) close(fd);
    return false;
  }
  // Some clients discard sequence 0 as an old packet at startup.
  session = (DsuSession){ .fd = fd, .peer = peer, .last = neutral, .sequence = 1 };
  atomic_store_explicit(&published_status, DSU_WAITING, memory_order_relaxed);
  metrics_event("dsu_open", 1);
  return true;
}

static void io_failure(const char *label, int code)
{
  // Report only the first error and a final count, even under pressure.
  if (!session.failed) metrics_event(label, code);
  if (session.failed < INT_MAX) ++session.failed;
}

static void reply(const struct sockaddr_in *dest, enum DsuRequest kind,
                  const DsuSample *sample, uint64_t us)
{
  uint8_t bytes[100];
  size_t n = dsu_reply(bytes, kind, sample, session.sequence, us);
  if (!n || n > sizeof(bytes)) return;
  ssize_t written = sendto(session.fd, bytes, n, 0, (const struct sockaddr *)dest, sizeof(*dest));
  if (written != (ssize_t)n) {
    io_failure("dsu_send_error", written < 0 ? errno : 0);
  } else if (kind == DSU_SUBSCRIBE && session.sent < INT_MAX) {
    ++session.sent;
  }
  if (kind == DSU_SUBSCRIBE) {
    ++session.sequence;
    session.report_us = us;
  }
}

static bool subscribed(uint64_t us)
{
  return session.peer.sin_port && us - session.renewed_us < LEASE_US;
}

void dsu_tick(const DsuSample *sample, uint64_t us)
{
  if (session.fd < 0) return;
  bool was_leased = session.peer.sin_port != 0;
  if (session.peer.sin_port && !subscribed(us)) {
    session.peer.sin_port = 0;
    metrics_event("dsu_expired", 1);
  }

  bool changed = sample != NULL;
  if (sample) {
    session.last = *sample;
    session.sampled_us = us;
    session.fresh = true;
  } else if (session.fresh && us - session.sampled_us >= STALE_US) {
    session.last = neutral;
    session.fresh = false;
    changed = true;
    if (session.peer.sin_port) metrics_event("dsu_stale", 1);
  }

  for (unsigned i = 0; i < MAX_REQUESTS_PER_TICK; ++i) {
    // One byte larger than the largest valid request so truncation is invalid.
    uint8_t bytes[29];
    struct sockaddr_in from = {0};
    socklen_t len = sizeof(from);
    ssize_t n = recvfrom(session.fd, bytes, sizeof(bytes), 0, (struct sockaddr *)&from, &len);
    if (n < 0) {
      if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
        io_failure("dsu_receive_error", errno);
      break;
    }
    enum DsuRequest kind = DSU_IGNORE;
    if (len == sizeof(from) && from.sin_family == AF_INET && from.sin_port &&
        from.sin_addr.s_addr == session.peer.sin_addr.s_addr && n < (ssize_t)sizeof(bytes))
      kind = dsu_parse(bytes, (size_t)n);

    if (kind == DSU_MOTOR_PROBE) {
      // Count only valid probes from the selected host. No reply or lease.
      if (session.motor_probes < INT_MAX) ++session.motor_probes;
    } else if (kind == DSU_VERSION || kind == DSU_PORT) {
      // A metadata query may use another socket. It never leases pad reports.
      reply(&from, kind, NULL, us);
    } else if (kind == DSU_SUBSCRIBE &&
               (!session.peer.sin_port || session.peer.sin_port == from.sin_port)) {
      if (!session.peer.sin_port) metrics_event("dsu_subscribed", 1);
      session.peer.sin_port = from.sin_port;
      session.renewed_us = us;
      changed = true;
    } else if (session.rejected < INT_MAX) {
      ++session.rejected;
    }
  }

  // An expired lease can be replaced during this same tick. Publish only
  // the final state to avoid flashing a false disconnection on the panel.
  bool leased = session.peer.sin_port != 0;
  if (leased != was_leased)
    atomic_store_explicit(&published_status, leased ? DSU_SUBSCRIBED : DSU_WAITING, memory_order_relaxed);

  // Coalesce duplicate subscription packets. Bound repeats on an idle VPAD.
  if (session.peer.sin_port && (changed || us - session.report_us >= KEEPALIVE_US))
    reply(&session.peer, DSU_SUBSCRIBE, &session.last, us);
}

void dsu_close(uint64_t us)
{
  if (session.fd < 0) return;
  if (subscribed(us))
    reply(&session.peer, DSU_SUBSCRIBE, &neutral, us);
  close(session.fd);
  atomic_store_explicit(&published_status, DSU_INACTIVE, memory_order_relaxed);
  metrics_event("dsu_reports", (int)session.sent);
  metrics_event("dsu_motor_probes", (int)session.motor_probes);
  metrics_event("dsu_rejected", (int)session.rejected);
  metrics_event("dsu_io_errors", (int)session.failed);
  session = (DsuSession){ .fd = -1 };
}
