/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../stats_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

int main(void)
{
    const char *failure = stats_cases();
    if (failure) {
        fprintf(stderr, "stats: %s\n", failure);
        return 1;
    }
    av_stats stats;
    av_stats_window w;
    CHECK(av_stats_init(&stats, 0, 120));
    /* Irregular rendering with exactly 60 completed updates. */
    for (unsigned i = 1; i <= 60; ++i)
        CHECK(av_stats_update(&stats, 2 * i, i % 3 != 0, 1, &w) == (i == 60));
    CHECK(w.elapsed == 120 && w.frames == 40 && w.steps == 60);
    CHECK(w.fps10 == 400 && w.steps10 == 600 && !w.saturated);
    for (unsigned i = 0; i < 65536; ++i)
        CHECK(!av_stats_update(&stats, 121, true, 0, &w));
    CHECK(av_stats_update(&stats, 240, false, 1, &w));
    CHECK(w.saturated && w.frames == UINT16_MAX && w.steps == 1 && w.steps10 == 10);
    for (unsigned i = 0; i < 258; ++i)
        CHECK(!av_stats_update(&stats, 241, false, 255, &w));
    CHECK(av_stats_update(&stats, 360, true, 1, &w));
    CHECK(w.saturated && w.frames == 1 && w.steps == UINT16_MAX && w.fps10 == 10);
    puts("stats: OK");
    return 0;
}
