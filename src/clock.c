/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Fixed ticks and catch-up from AGONZONE gameplay.c and AGONOIDS main.c. */
#include <agonvec/clock.h>

bool av_clock_init(av_clock *clock, av_tick now, unsigned interval, unsigned limit)
{
    if (!clock || !interval || interval > UINT8_MAX || !limit || limit > UINT8_MAX)
        return false;
    clock->interval = interval;
    clock->limit = limit;
    clock->paused = false;
    av_clock_reset(clock, now);
    return true;
}

uint8_t av_clock_advance(av_clock *clock, av_tick now)
{
    clock->limited = false;
    if (clock->paused) return 0;
    av_tick delta = av_elapsed(now, clock->last);
    if (!delta) return 0;
    clock->last = now;

    /* Both games: two ticks per update. The odd tick plus this delta
     * fits a byte, so the ADL compiler emits a mask and a single shift. */
    if (clock->interval == 2 && delta < UINT8_MAX) {
        uint8_t ticks = delta + clock->phase;
        clock->phase = ticks & 1;
        uint8_t count = ticks >> 1;
        if (count <= clock->limit) return count;
        clock->limited = true;
        return clock->limit;
    }

    /* Consume the first partial step without adding phase to a full-width
     * delta. Even AV_TICK_MAX plus a pending tick must not wrap away. */
    unsigned interval = clock->interval;
    unsigned left = interval - clock->phase;
    if (delta < left) {
        clock->phase += delta;
        return 0;
    }
    delta -= left;
    if (delta < interval) {
        clock->phase = delta;
        return 1;
    }
    clock->phase = delta % interval;
    unsigned extra = delta / interval;
    if (extra < clock->limit) return 1 + extra;
    clock->limited = true;
    return clock->limit;
}
