#pragma once
#include <stdbool.h>

// Owner resets cancellation only between user actions. Work data may be on
// its stack because job_run always joins, including when B or HOME interrupts.
void job_reset(void);
bool job_cancelled(void);
bool job_exiting(void);
int job_run(int (*fn)(void*), void *data, bool interrupt_stream);

// Permit one short unpair request after a user cancellation, once the
// interrupted worker has joined. No new requests during ProcUI shutdown.
bool job_begin_rollback(void);
void job_end_rollback(void);
