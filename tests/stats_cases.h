/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_STATS_CASES_H
#define AGONVEC_TEST_STATS_CASES_H

#include <agonvec/stats.h>
#include <stddef.h>

static const char *stats_cases(void)
{
    av_stats a, b;
    av_stats_window w = {.elapsed = 77};
    if (!av_stats_init(&a, AV_TICK_MAX - 59, 120) || !av_stats_init(&b, 0, 100) ||
        av_stats_init(NULL, 0, 120) || av_stats_init(&a, 0, 0) ||
        av_stats_init(&a, 0, 256)) return "stats init";
    if (av_stats_update(&a, AV_TICK_MAX, true, 3, &w) ||
        av_stats_update(&a, 59, false, 4, &w) || w.elapsed != 77 ||
        !av_stats_update(&a, 60, true, 0, &w) || w.elapsed != 120 ||
        w.frames != 2 || w.steps != 7 || w.fps10 != 20 || w.steps10 != 70 ||
        w.saturated) return "stats boundary";
    if (!av_stats_update(&b, 150, false, 5, &w) || w.elapsed != 150 ||
        w.frames || w.fps10 || w.steps != 5 || w.steps10 != 33) return "steps only";
    if (!av_stats_update(&a, 241, true, 0, &w) || w.elapsed != 181 || w.steps ||
        w.steps10 || w.frames != 1 || w.fps10 != 6) return "frame only";
    if (!av_stats_update(&a, 361, false, 0, &w) || w.frames || w.steps ||
        w.fps10 || w.steps10 || w.saturated) return "idle";
    /* Prepared high counts exercise wide numerators without a long warm-up. */
    if (!av_stats_init(&a, 0, 255)) return "rate";
    a.frames = UINT16_MAX - 1;
    a.steps = UINT16_MAX - 255;
    if (!av_stats_update(&a, 255, true, 255, &w) || w.saturated ||
        w.fps10 != 655350u || w.steps10 != 655350u) return "wide rate";
    a.frames = UINT16_MAX;
    a.steps = UINT16_MAX - 1;
    if (av_stats_update(&a, 256, true, 2, &w) ||
        !av_stats_update(&a, 510, false, 0, &w) || !w.saturated ||
        w.frames != UINT16_MAX || w.steps != UINT16_MAX ||
        w.fps10 != 655350u || w.steps10 != 655350u) return "saturation";
    if (!av_stats_update(&a, 509, false, 0, &w) || w.elapsed != AV_TICK_MAX ||
        w.frames || w.steps || w.saturated) return "stats reset";
    return NULL;
}

#endif
