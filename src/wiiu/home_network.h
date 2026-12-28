// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

// One control-stream lifetime. The caller serializes access with a dedicated mutex.
typedef struct {
    uint32_t expected, repaired, residual, idr, gaps, jitterSum, intervals;
    uint32_t frame, timestamp, arrival;
    bool started;
} HomeNetwork;

static inline void home_network_block(HomeNetwork *n, unsigned expected, unsigned received, bool success) {
    if (received>expected) return;
    n->expected+=expected;
    if (success) n->repaired+=expected-received;
    else n->residual+=expected-received;
}

// First observed block per frame, RTP clock 90 kHz. Count wholly unseen frames
// separately because we don't know their data/parity split.
static inline void home_network_frame(HomeNetwork *n, uint32_t frame, uint32_t timestamp, uint32_t arrival) {
    if (n->started) {
        uint32_t step=frame-n->frame;
        if (!step || step>0x7fffffffu) return;
        uint32_t ticks=timestamp-n->timestamp, elapsed=arrival-n->arrival;
        if (step>1) n->gaps+=step-1;
        else if (ticks && ticks<=90000 && elapsed<=1000) {
            uint32_t delta=ticks>90*elapsed ? ticks-90*elapsed : 90*elapsed-ticks;
            n->jitterSum+=delta*1000/90;
            ++n->intervals;
        }
    } else if (frame>1 && frame<=1001) {
        // Negotiated Home capture starts at one. Ignore unknown or wrapped
        // origins beyond the receiver's 1000-gap report range.
        n->gaps+=frame-1;
    }
    n->started=true;
    n->frame=frame;
    n->timestamp=timestamp;
    n->arrival=arrival;
}

// Only a previously staged prefix with no pending shards can conceal a
// completely absent continuation block. A partial block already has residuals.
static inline bool home_network_incomplete(uint32_t pending, uint32_t staged,
                                           uint32_t frame, uint32_t nextFrame,
                                           unsigned block, unsigned nextBlock) {
    return !pending && staged && (frame!=nextFrame || block!=nextBlock);
}

static inline void home_network_pack(HomeNetwork *n, uint32_t trial, uint32_t window, unsigned char out[40]) {
    const uint32_t fields[]={1,trial,window,n->expected,n->repaired,n->residual,n->gaps,n->idr,
        n->intervals ? n->jitterSum/n->intervals : 0,n->intervals};
    for (unsigned i=0;i<10;i++)
        for (unsigned j=0;j<4;j++) out[4*i+j]=(unsigned char)(fields[i]>>(8*j));
    n->expected=n->repaired=n->residual=n->gaps=n->idr=n->jitterSum=n->intervals=0;
}

// Caller holds the transport lock. Never reset counters on a repeated poll.
static inline bool home_network_take(HomeNetwork *n, uint32_t trial, uint32_t window,
                                     uint32_t *last, unsigned char out[40]) {
    if (!trial || window<=*last) return false;
    home_network_pack(n,trial,window,out);
    *last=window;
    return true;
}

#ifdef __WIIU__
void homeRecordBlock(unsigned expected, unsigned received, bool success);
void homeRecordIncomplete(void);
void homeRecordFrame(uint32_t frame, uint32_t timestamp, uint32_t arrival);
#endif
