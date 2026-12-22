/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_STATS_H
#define AGONVEC_STATS_H

#include <agonvec/clock.h>

typedef struct {
    av_tick start;
    unsigned frames, steps;  /* Native accumulators, saturate at UINT16_MAX. */
    uint8_t ticks_per_second;
    bool saturated;
} av_stats;

typedef struct {
    av_tick elapsed;
    uint16_t frames, steps;
    unsigned fps10, steps10;  /* per second, in tenths, rounded down */
    bool saturated;
} av_stats_window;

/* Supply the nominal tick rate (1..255), not the display refresh rate. */
bool av_stats_init(av_stats *stats, av_tick now, unsigned ticks_per_second);

/* Count actual events, including the closing sample. Return true and
 * replace *out only after at least one nominal second has elapsed. */
bool av_stats_update(av_stats *stats, av_tick now, bool frame, uint8_t completed,
                     av_stats_window *out);

#endif
