/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_BENCHMARK_RUN_H
#define AGONVEC_BENCHMARK_RUN_H

#include <agonvec/benchmark.h>

enum {
    AV_BENCHMARK_IDLE, AV_BENCHMARK_ACTIVE, AV_BENCHMARK_COMPLETE,
    AV_BENCHMARK_ABORTED, AV_BENCHMARK_FAILED
};

/* Zero-initialize for IDLE. Read fields directly; only the controller writes. */
typedef struct {
    uint32_t completed;
    uint32_t budget;
    uint8_t status;
} av_benchmark_run;

/* A successful init starts a new run. Failure leaves the previous state intact. */
static inline bool av_benchmark_run_init(av_benchmark_run *run, const av_benchmark_result *result)
{
    if (!run || !result || !result->profile || !result->steps) return false;
    run->completed = 0;
    run->budget = result->steps;
    run->status = AV_BENCHMARK_ACTIVE;
    return true;
}

static inline bool av_benchmark_can_step(const av_benchmark_run *run)
{
    return run->status == AV_BENCHMARK_ACTIVE;
}

/* Call once after a complete simulation update. While active, completed < budget. */
static inline void av_benchmark_step_done(av_benchmark_run *run)
{
    if (!av_benchmark_can_step(run)) return;
    if (++run->completed == run->budget) run->status = AV_BENCHMARK_COMPLETE;
}

static inline void av_benchmark_abort(av_benchmark_run *run)
{
    if (av_benchmark_can_step(run)) run->status = AV_BENCHMARK_ABORTED;
}

static inline void av_benchmark_fail(av_benchmark_run *run)
{
    if (av_benchmark_can_step(run)) run->status = AV_BENCHMARK_FAILED;
}

#endif
