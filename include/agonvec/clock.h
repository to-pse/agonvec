/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_CLOCK_H
#define AGONVEC_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

/* Raw low 24 bits of MOS time. Host arithmetic models the same wrap. */
#ifdef __ez80__
typedef uint24_t av_tick;
#else
typedef uint32_t av_tick;
#endif
#define AV_TICK_MAX 0xffffffu

/* The actual span since start must be less than one counter revolution. */
static inline av_tick av_elapsed(av_tick now, av_tick start)
{
    return (now - start) & AV_TICK_MAX;
}

static inline bool av_expired(av_tick now, av_tick start, av_tick ticks)
{
    return av_elapsed(now, start) >= ticks;
}

static inline av_tick av_remaining(av_tick now, av_tick start, av_tick ticks)
{
    av_tick elapsed = av_elapsed(now, start);
    return elapsed < ticks ? ticks - elapsed : 0;
}

static inline void av_restart(av_tick *start, av_tick now)
{
    *start = now;
}

/* Caller-owned state. Read phase (ticks) and limited after each advance. */
typedef struct {
    av_tick last;
    uint8_t interval, limit, phase;
    bool paused, limited;
} av_clock;

/* Exact ticks per step and maximum steps per advance: both 1..255. */
bool av_clock_init(av_clock *clock, av_tick now, unsigned interval, unsigned limit);
uint8_t av_clock_advance(av_clock *clock, av_tick now);

/* Freeze at the last sample. Advance first to account for time up to pause. */
static inline void av_clock_pause(av_clock *clock)
{
    clock->paused = true;
}

static inline void av_clock_resume(av_clock *clock, av_tick now)
{
    if (clock->paused) {
        clock->last = now;
        clock->paused = false;
    }
}

/* Discard pending time and phase; retain configuration and pause state. */
static inline void av_clock_reset(av_clock *clock, av_tick now)
{
    clock->last = now;
    clock->phase = 0;
    clock->limited = false;
}

#endif
