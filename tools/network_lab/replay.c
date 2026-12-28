// SPDX-License-Identifier: GPL-3.0-or-later
// Offline replay against the in-tree RTP video queue and Reed-Solomon codec.
// One process, one queue at a time. No sockets, threads or wall-clock samples.
#include "Limelight-internal.h"
#include "rs.h"
#include <inttypes.h>

#define SCHEDULE "frame,start_us,shards,fec_percent,offset_us"
#define TRACE "id,frame,start_us,delivered,arrival_us,latency_us,recovered,verified_bytes,late"
#define MAX_PACKETS 1000000
#define INPUT "id,seed,frames,fps,packet_size,blocks,data_shards,fec_percent," \
              "gap_us,delay_us,jitter_us,loss_ppm,burst,reorder_ppm,reorder_us,start_seq"
#define OUTPUT "sent,dropped,reordered,rejected,delivered,lost,recovered,late," \
               "p50_us,p95_us,max_us,verified_bytes"

typedef struct {
    uint32_t seed, frames, fps, packet_size, blocks, data, fec;
    uint32_t gap, delay, jitter, loss, burst, reorder, extra, start;
    uint32_t bytes;
    char id[64];
} Config;

typedef struct {
    uint64_t start, finish;
    uint32_t number, first, data, fec, shards, recovered;
    bool delivered;
} Frame;

typedef struct {
    Frame *frame;
    uint64_t arrival;
    uint32_t index;
} Event;

typedef struct {
    uint32_t sent, dropped, reordered, rejected, delivered, recovered, late;
    uint64_t *latencies;
    Frame *frames;
    uint64_t now, verified;
    uint32_t last_frame, in_frame;
    bool *accepted;
} Replay;

static Config cfg;
static Replay run;

// Host-side edges used by RtpVideoQueue.c. Neither notification is a ground
// truth counter: speculative loss can be withdrawn, and trailing losses need
// not trigger a callback. Count only complete frames at the depacketizer edge.
STREAM_CONFIGURATION StreamConfig;
CONNECTION_LISTENER_CALLBACKS ListenerCallbacks;
int AppVersionQuad[4] = {7, 1, 431, -1};
uint64_t PltGetMillis(void) { return 1000 + run.now / 1000; }
void connectionSawFrame(uint32_t frame) { (void)frame; }
void notifyFrameLost(unsigned int frame, bool speculative) { (void)frame; (void)speculative; }
void connectionSendFrameFecStatus(PSS_FRAME_FEC_STATUS status) { (void)status; }

static void check(bool valid, const char *why) {
    if (!valid) {
        fprintf(stderr, "replay failure: %s\n", why);
        exit(1);
    }
}

static void *allocate(size_t count, size_t size) {
    void *p = calloc(count, size);
    check(p != NULL, "allocation");
    return p;
}

static uint32_t pts(const Frame *f) {
    return (f->start * 90 + 500) / 1000;
}

static uint8_t flags(const Frame *f, uint32_t shard) {
    return FLAG_CONTAINS_PIC_DATA | (shard == 0 ? FLAG_SOF : 0) |
           (shard + 1 == f->data ? FLAG_EOF : 0);
}

static uint8_t blocks(const Frame *f, uint32_t index) {
    return ((cfg.blocks - 1) << 6) | (((index - f->first) / f->shards) << 4);
}

static uint64_t payload_bytes(const Frame *f) {
    return (uint64_t)cfg.blocks * f->data * (cfg.packet_size - sizeof(NV_VIDEO_PACKET));
}

static uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

// Unique content per packet. Regenerate independently of packet ownership,
// including data shards that never reached the receiver.
static void payload(uint8_t *p, uint32_t index) {
    uint32_t state = index + 1;
    for (size_t i = 0; i < cfg.packet_size - sizeof(NV_VIDEO_PACKET); ++i)
        p[i] = (uint8_t)next_random(&state);
}

void queueRtpPacket(PRTPV_QUEUE_ENTRY entry) {
    PRTP_PACKET rtp = entry->packet;
    PNV_VIDEO_PACKET nv = (void *)((uint8_t *)rtp + MAX_RTP_HEADER_SIZE);
    check(!entry->isParity && entry->length == (int)cfg.bytes, "invalid data size or parity submitted");
    if (run.in_frame == 0) {
        check(nv->frameIndex > run.last_frame && nv->frameIndex <= cfg.frames, "frame order");
        run.last_frame = nv->frameIndex;
    }
    Frame *f = &run.frames[run.last_frame - 1];
    uint32_t shard = run.in_frame % f->data;
    uint32_t index = f->first + (run.in_frame / f->data) * f->shards + shard;
    check(rtp->sequenceNumber == U16(cfg.start + index) && rtp->timestamp == pts(f) &&
          nv->frameIndex == f->number && nv->multiFecBlocks == blocks(f, index) &&
          nv->streamPacketIndex == ((cfg.start + index) << 8) &&
          nv->flags == flags(f, shard), "packet order or metadata");
    uint8_t expected[1472];
    payload(expected, index);
    check(memcmp(nv + 1, expected, cfg.packet_size - sizeof(*nv)) == 0, "payload mismatch");
    if (!run.accepted[index]) ++f->recovered;
    if (++run.in_frame == cfg.blocks * f->data) {
        f->delivered = true;
        f->finish = run.now;
        run.recovered += f->recovered;
        run.verified += payload_bytes(f);
        uint64_t elapsed = run.now - f->start;
        run.latencies[run.delivered++] = elapsed;
        if (elapsed * cfg.fps > 1000000) ++run.late;
        run.in_frame = 0;
    }
    free(rtp);
}

// Match Home stream.cpp: encode the data header and bytes, then overlay the
// transport fields (including FEC info) on both the original and parity shards.
static void headers(uint8_t *buf, const Frame *f, uint32_t index) {
    PRTP_PACKET rtp = (void *)buf;
    PNV_VIDEO_PACKET nv = (void *)(buf + MAX_RTP_HEADER_SIZE);
    // The receive loop converts RTP to host order *before* calling the queue.
    rtp->header = 0x80 | FLAG_EXTENSION;
    rtp->sequenceNumber = U16(cfg.start + index);
    rtp->timestamp = pts(f);
    nv->frameIndex = LE32(f->number);
    nv->multiFecBlocks = blocks(f, index);
    uint32_t shard = (index - f->first) % f->shards;
    nv->fecInfo = LE32((f->data << 22) | (shard << 12) | (f->fec << 4));
}

static void make_data(uint8_t *buf, const Frame *f, uint32_t index) {
    memset(buf, 0, MAX_RTP_HEADER_SIZE + sizeof(NV_VIDEO_PACKET));
    PNV_VIDEO_PACKET nv = (void *)(buf + MAX_RTP_HEADER_SIZE);
    nv->frameIndex = LE32(f->number);
    nv->multiFecBlocks = blocks(f, index);
    nv->multiFecFlags = 0x10;
    nv->streamPacketIndex = LE32((cfg.start + index) << 8);
    nv->flags = flags(f, (index - f->first) % f->shards);
    payload((uint8_t *)(nv + 1), index);
}

typedef struct {
    reed_solomon *rs;
    uint8_t *scratch[DATA_SHARDS_MAX];
    uint32_t cached;
} Sender;

static void receive(Sender *sender, PRTP_VIDEO_QUEUE queue, const Frame *f, uint32_t index) {
    uint32_t shard = (index - f->first) % f->shards;
    uint8_t *buf = allocate(1, cfg.bytes + sizeof(RTPV_QUEUE_ENTRY));
    if (shard < f->data) {
        make_data(buf, f, index);
    } else {
        // Materialize parity lazily from the whole *original* block, including
        // dropped shards. Keep one block of scratch space regardless of run length.
        uint32_t base = index - shard;
        if (sender->cached != base) {
            if (!sender->rs || sender->rs->data_shards != (int)f->data ||
                sender->rs->shards != (int)f->shards) {
                if (sender->rs) reed_solomon_release(sender->rs);
                sender->rs = reed_solomon_new(f->data, f->shards - f->data);
                check(sender->rs != NULL, "sender init");
            }
            for (uint32_t i = 0; i < f->data; ++i)
                make_data(sender->scratch[i], f, base + i);
            check(reed_solomon_encode(sender->rs, sender->scratch, f->shards, cfg.bytes) == 0,
                  "parity encode");
            sender->cached = base;
        }
        memcpy(buf, sender->scratch[shard], cfg.bytes);
    }
    headers(buf, f, index);
    run.accepted[index] = true;
    if (RtpvAddPacket(queue, (void *)buf, cfg.bytes, (void *)(buf + cfg.bytes)) == RTPF_RET_REJECTED) {
        // A late original can still arrive after FEC repair but before
        // subsequent blocks complete. It was never used to build this frame.
        run.accepted[index] = false;
        ++run.rejected;
        free(buf);
    }
    check(!run.in_frame, "partial submission");
}

static int order(const void *pa, const void *pb) {
    const Event *a = pa, *b = pb;
    if (a->arrival != b->arrival) return a->arrival < b->arrival ? -1 : 1;
    return (a->index > b->index) - (a->index < b->index);
}

static int duration(const void *pa, const void *pb) {
    uint64_t a = *(const uint64_t *)pa, b = *(const uint64_t *)pb;
    return (a > b) - (a < b);
}

static uint64_t percentile(uint32_t p) {
    return run.delivered ? run.latencies[(run.delivered * p + 99) / 100 - 1] : 0;
}

// Small, unquoted, decimal-only CSV dialect. Reject incomplete/overlong rows,
// embedded NULs, signed inputs and overflow before coercion to protocol fields.
static int read_line(FILE *fp, char line[512]) {
    int c;
    size_t n = 0;
    while ((c = getc(fp)) != EOF && c != '\n') {
        if (n == 511 || !c) return -1;
        line[n++] = (char)c;
    }
    if (c == EOF && (ferror(fp) || !n)) return ferror(fp) ? -1 : 0;
    if (n && line[n-1] == '\r') --n;
    line[n] = 0;
    return 1;
}

static bool number(const char **s, uint64_t *v) {
    if (**s < '0' || **s > '9') return false;
    *v = 0;
    do {
        unsigned digit = *(*s)++ - '0';
        if (*v > (UINT64_MAX - digit) / 10) return false;
        *v = *v * 10 + digit;
    } while (**s >= '0' && **s <= '9');
    return true;
}

static bool geometry(uint32_t data, uint32_t fec) {
    return data && data <= DATA_SHARDS_MAX && fec <= 255 &&
           data + (data * fec + 99) / 100 <= DATA_SHARDS_MAX;
}

static bool plan(const char *schedule, uint64_t **offsets) {
    char line[512];
    FILE *fp = NULL;
    bool valid = false;
    if (schedule) {
        if (cfg.blocks != 1 || !(fp = fopen(schedule, "r"))) return false;
        if (read_line(fp, line) != 1 || strcmp(line, SCHEDULE)) goto done;
        *offsets = allocate(MAX_PACKETS, sizeof(uint64_t));
    }
    for (uint32_t i = 0; i < cfg.frames; ++i) {
        Frame *f = &run.frames[i];
        f->number = i + 1;
        f->first = run.sent;
        f->start = (uint64_t)i * 1000000 / cfg.fps;
        f->data = cfg.data;
        f->fec = cfg.fec;
        uint32_t j = 0;
        do {
            if (fp) {
                const char *s = line;
                uint64_t id, start, data, fec, offset;
                if (read_line(fp, line) != 1 ||
                    !number(&s, &id) || *s++ != ',' || !number(&s, &start) || *s++ != ',' ||
                    !number(&s, &data) || *s++ != ',' || !number(&s, &fec) || *s++ != ',' ||
                    !number(&s, &offset) || *s || id != f->number || start > 86400000000ULL ||
                    data > DATA_SHARDS_MAX || fec > 255 || offset > 10000000) goto done;
                if (j == 0) {
                    if (i && start < run.frames[i-1].start) goto done;
                    f->start = start;
                    f->data = (uint32_t)data;
                    f->fec = (uint32_t)fec;
                } else if (f->start != start || f->data != data || f->fec != fec ||
                           offset < (*offsets)[run.sent + j - 1]) goto done;
                if (run.sent + j >= MAX_PACKETS) goto done;
                (*offsets)[run.sent + j] = offset;
            }
            if (!j) {
                if (!geometry(f->data, f->fec)) goto done;
                f->shards = f->data + (f->data * f->fec + 99) / 100;
                if (run.sent + f->shards * cfg.blocks > MAX_PACKETS) goto done;
            }
            ++j;
        } while (fp && j < f->shards);
        run.sent += f->shards * cfg.blocks;
    }
    valid = !fp || read_line(fp, line) == 0;
done:
    if (fp) fclose(fp);
    return valid;
}

static void trace_frames(FILE *trace) {
    for (uint32_t i = 0; i < cfg.frames; ++i) {
        const Frame *f = &run.frames[i];
        fprintf(trace, "%s,%u,%" PRIu64 ",", cfg.id, f->number, f->start);
        if (!f->delivered) {
            fputs("0,,,0,0,0\n", trace);
        } else {
            uint64_t latency = f->finish - f->start;
            fprintf(trace, "1,%" PRIu64 ",%" PRIu64 ",%u,%" PRIu64 ",%d\n",
                    f->finish, latency, f->recovered, payload_bytes(f), latency * cfg.fps > 1000000);
        }
    }
}

static bool replay(const char *schedule, FILE *trace, const char *line) {
    uint64_t *offsets = NULL;
    run = (Replay){.frames = allocate(cfg.frames, sizeof(Frame))};
    if (!plan(schedule, &offsets)) {
        free(run.frames);
        free(offsets);
        return false;
    }
    RTP_VIDEO_QUEUE queue;
    StreamConfig.packetSize = cfg.packet_size;
    RtpvInitializeQueue(&queue);
    // Established stream window. A fresh queue otherwise treats initial
    // numbers in the upper half of the 16-bit space as stale.
    queue.nextContiguousSequenceNumber = cfg.start;
    Sender sender = {.cached = UINT32_MAX};
    uint8_t *scratch = allocate(DATA_SHARDS_MAX, cfg.bytes);
    for (unsigned i = 0; i < DATA_SHARDS_MAX; ++i) sender.scratch[i] = scratch + i * cfg.bytes;
    run.accepted = allocate(run.sent, sizeof(bool));
    run.latencies = allocate(cfg.frames, sizeof(uint64_t));
    Event *events = allocate(run.sent, sizeof(Event));
    uint32_t state = cfg.seed ? cfg.seed : UINT32_MAX;
    uint32_t remaining = 0, count = 0;
    uint64_t send = 0;
    Frame *f = run.frames;
    for (uint32_t i = 0; i < run.sent; ++i) {
        if (i >= f->first + f->shards * cfg.blocks) ++f;
        uint64_t due = f->start + (offsets ? offsets[i] : 0);
        if (send < due) send = due;
        // Always consume three draws so comparisons at equal seed share the
        // exact same jitter/hold decisions even when loss parameters change.
        uint32_t loss = next_random(&state) % 1000000;
        uint32_t jitter = next_random(&state) % (cfg.jitter + 1);
        uint32_t hold = next_random(&state) % 1000000 < cfg.reorder ? cfg.extra : 0;
        if (!remaining && loss < cfg.loss) remaining = cfg.burst;
        if (remaining) {
            --remaining;
            ++run.dropped;
        } else {
            events[count++] = (Event){f, send + cfg.delay + jitter + hold, i};
        }
        send += cfg.gap;
    }
    qsort(events, count, sizeof(Event), order);
    uint32_t highest = 0;
    for (uint32_t i = 0; i < count; ++i) {
        run.now = events[i].arrival;
        if (events[i].index < highest) ++run.reordered;
        else highest = events[i].index;
        receive(&sender, &queue, events[i].frame, events[i].index);
    }
    qsort(run.latencies, run.delivered, sizeof(uint64_t), duration);
    if (trace) trace_frames(trace);
    fputs(line, stdout);
    printf(",%u,%u,%u,%u,%u,%u,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
           run.sent, run.dropped, run.reordered, run.rejected, run.delivered,
           cfg.frames - run.delivered, run.recovered, run.late, percentile(50),
           percentile(95), percentile(100), run.verified);
    free(events);
    free(run.accepted);
    free(run.latencies);
    RtpvCleanupQueue(&queue);
    if (sender.rs) reed_solomon_release(sender.rs);
    free(scratch);
    free(run.frames);
    free(offsets);
    return true;
}

static bool parse(const char *s) {
    const char *alpha = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
    size_t n = strcspn(s, ",");
    if (!n || n > 63 || !strchr(alpha, *s)) return false;
    for (size_t i = 1; i < n; ++i)
        if (!strchr(alpha, s[i]) && s[i] != '-' && s[i] != '.') return false;
    memcpy(cfg.id, s, n);
    cfg.id[n] = 0;
    s += n;
    uint32_t *fields[] = {&cfg.seed, &cfg.frames, &cfg.fps, &cfg.packet_size, &cfg.blocks,
                          &cfg.data, &cfg.fec, &cfg.gap, &cfg.delay, &cfg.jitter, &cfg.loss,
                          &cfg.burst, &cfg.reorder, &cfg.extra, &cfg.start};
    for (size_t i = 0; i < sizeof(fields)/sizeof(*fields); ++i) {
        uint64_t v;
        if (*s++ != ',' || !number(&s, &v) || v > UINT32_MAX) return false;
        *fields[i] = (uint32_t)v;
    }
    if (*s || !cfg.frames || cfg.frames > 36000 || !cfg.fps || cfg.fps > 240 ||
        cfg.packet_size < 64 || cfg.packet_size > 1472 || cfg.packet_size % 16 ||
        !cfg.blocks || cfg.blocks > 4 || !geometry(cfg.data, cfg.fec) ||
        cfg.gap > 1000000 || cfg.delay > 10000000 || cfg.jitter > 10000000 ||
        cfg.loss > 1000000 || !cfg.burst || cfg.burst > 1000000 || cfg.reorder > 1000000 ||
        cfg.extra > 10000000 || cfg.start > UINT16_MAX) return false;
    cfg.bytes = cfg.packet_size + MAX_RTP_HEADER_SIZE;
    return true;
}

int main(int argc, char **argv) {
    const char *schedule = NULL, *path = NULL;
    FILE *trace = NULL;
    for (int i = 1; i < argc; i += 2) {
        if (i+1 < argc && !strcmp(argv[i], "--schedule") && !schedule) schedule = argv[i+1];
        else if (i+1 < argc && !strcmp(argv[i], "--trace") && !path) path = argv[i+1];
        else {
            fprintf(stderr, "usage: rtplab [--schedule schedule.csv] [--trace trace.csv] < scenarios.csv\n");
            return 2;
        }
    }
    char line[512];
    if (read_line(stdin, line) != 1 || strcmp(line, INPUT)) {
        fprintf(stderr, "expected %s\n", INPUT);
        return 2;
    }
    if (path) {
        if (!(trace = fopen(path, "wx"))) {
            fprintf(stderr, "cannot create new trace output\n");
            return 2;
        }
        fputs(TRACE "\n", trace);
    }
    puts(INPUT "," OUTPUT);
    unsigned row = 1;
    int status;
    while ((status = read_line(stdin, line)) != 0) {
        ++row;
        if (status < 0 || !parse(line) || !replay(schedule, trace, line)) {
            fprintf(stderr, "invalid scenario or schedule at scenario CSV row %u\n", row);
            return 2;
        }
    }
    if (row < 2) return 2;
    if (trace && (ferror(trace) || fclose(trace))) return 1;
    return fflush(stdout) || ferror(stdout) ? 1 : 0;
}
