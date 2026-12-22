/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Elapsed-window tenths from AGONOIDS main.c and benchmark.c. */
#include <agonvec/stats.h>

static void restart(av_stats *stats, av_tick now)
{
    stats->start = now;
    stats->frames = stats->steps = 0;
    stats->saturated = false;
}

bool av_stats_init(av_stats *stats, av_tick now, unsigned ticks_per_second)
{
    if (!stats || !ticks_per_second || ticks_per_second > UINT8_MAX) return false;
    stats->ticks_per_second = ticks_per_second;
    restart(stats, now);
    return true;
}

bool av_stats_update(av_stats *stats, av_tick now, bool frame, uint8_t completed,
                     av_stats_window *out)
{
    if (frame) {
        if (stats->frames == UINT16_MAX) stats->saturated = true;
        else ++stats->frames;
    }
    unsigned steps = (unsigned)stats->steps + completed;
    if (steps > UINT16_MAX) {
        steps = UINT16_MAX;
        stats->saturated = true;
    }
    stats->steps = steps;
    av_tick elapsed = av_elapsed(now, stats->start);
    if (elapsed < stats->ticks_per_second) return false;

    out->elapsed = elapsed;
    out->frames = stats->frames;
    out->steps = steps;
    out->saturated = stats->saturated;
    /* 65535 * 255 * 10 needs 28 bits. Only scale at the window boundary. */
    uint16_t scale = stats->ticks_per_second * 10u;
    out->fps10 = (uint32_t)stats->frames * scale / elapsed;
    out->steps10 = (uint32_t)steps * scale / elapsed;
    restart(stats, now);
    return true;
}
