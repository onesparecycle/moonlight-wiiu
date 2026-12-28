// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    const char *name;
    unsigned width,height,fps,bytes,crc;
} DecoderCase;
typedef struct {
    const char *mode,*error;
    char filename[48];
    unsigned index,count,frames,failed,completed;
    unsigned pass,passes,files[3],prior_failed;
    int fps_tenths, p99_us;
    unsigned output_p99_us, lag_frames;
    bool running;
} DecoderLab;
extern DecoderLab bench;
extern const DecoderCase bench_cases[];
enum { BENCH_STANDARD, BENCH_EXTENDED, BENCH_REPEAT };
void bench_start(unsigned depth);
void bench_tick(void);
void bench_stop(void);
void bench_draw(void *texture, unsigned phase);
unsigned bench_tv_height(void);
// output_id is the ID of the confirmed surface, or zero when no picture arrived.
int bench_submit(char *data, int length, int number, unsigned *execute_us,
                 void **out, unsigned *output_id);
