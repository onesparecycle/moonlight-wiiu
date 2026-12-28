// SPDX-License-Identifier: MIT
// Copyright (c) 2026 WarpU contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
#pragma once
#include <stdint.h>

// Caller owns one zero-initialized state per session. Observe decoded outputs,
// including those replaced before presentation. Never infer network latency.
typedef struct {
  uint64_t previous_us;
  unsigned intervals[7], count, budget_us;
} delivery_cadence_t;

static inline unsigned delivery_observe(delivery_cadence_t *c, uint64_t now)
{
  uint64_t delta = now - c->previous_us;
  c->previous_us = now;
  if (!c->budget_us || delta > 125000) {
    // Includes clock reversal. Start conservatively after an idle period.
    c->count = 0;
    return c->budget_us = 40000;
  }
  // Median of seven intervals rejects isolated bursts and late outputs.
  // Non-overlapping windows and a dead band limit policy chatter.
  unsigned i = c->count++;
  while (i && c->intervals[i - 1] > delta) {
    c->intervals[i] = c->intervals[i - 1];
    --i;
  }
  c->intervals[i] = (unsigned)delta;
  if (c->count == 7) {
    if (c->intervals[3] <= 21000) c->budget_us = 20000;
    if (c->intervals[3] >= 26000) c->budget_us = 40000;
    c->count = 0;
  }
  return c->budget_us;
}
