/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../clock_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

/* The reference has room for a full 24-bit delta plus the previous phase.
 * Divide the whole sum, independently of the ADL fast path and split. */
static void sequence(unsigned interval, unsigned limit)
{
    static const unsigned special[] = {
        0, 1, 2, 3, 15, 16, 17, 18, 19, 254, 255, 256, 509, 510, 511, 512,
        65535, 65536, 0x7fffff, 0x800000, 0xfffffe, 0xffffff
    };
    av_tick now = 0xfffff1;
    av_clock clock;
    CHECK(av_clock_init(&clock, now, interval, limit));
    uint32_t seed = 16, phase = 0;
    for (unsigned i = 0; i < 20000; ++i) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t delta = i % 3 == 0 ? special[(i / 3) % (sizeof special / sizeof special[0])]
                                    : (seed >> 8) % (i % 3 == 1 ? 40u : 0x1000000u);
        now = (now + delta) & AV_TICK_MAX;
        uint32_t sum = delta + phase;
        uint32_t due = sum / interval;
        phase = sum % interval;
        CHECK(av_clock_advance(&clock, now) == (due > limit ? limit : due));
        CHECK(clock.phase == phase && clock.limited == (due > limit));
    }
}

static void partition(void)
{
    av_clock slow, fast;
    CHECK(av_clock_init(&slow, 0, 7, 8) && av_clock_init(&fast, 0, 7, 8));
    unsigned a = 0, b = 0;
    for (unsigned now = 1; now <= 1200000; ++now) {
        a += av_clock_advance(&fast, now);
        if (!(now % 40)) b += av_clock_advance(&slow, now);
    }
    CHECK(a == 1200000 / 7 && b == a && slow.phase == fast.phase && fast.phase == 1200000 % 7);
    av_clock_pause(&slow);
    av_clock_reset(&slow, 0);
    av_clock_resume(&slow, 0);
    CHECK(!av_clock_init(&slow, 1, 0, 1));
    CHECK(!av_clock_init(&slow, 1, 1, 256));
    CHECK(slow.interval == 7 && slow.limit == 8 && !slow.phase && !slow.last);
    av_clock_pause(&slow);
    CHECK(!av_clock_advance(&slow, AV_TICK_MAX));
    av_clock_resume(&slow, 5);
    CHECK(!av_clock_advance(&slow, 11) && slow.phase == 6);
}

int main(void)
{
    const char *failure = clock_cases();
    if (failure) {
        fprintf(stderr, "clock: %s\n", failure);
        return 1;
    }
    const unsigned intervals[] = {1, 2, 3, 7, 20, 120, 128, 254, 255};
    const unsigned limits[] = {1, 2, 8, 127, 255};
    for (size_t i = 0; i < sizeof intervals / sizeof intervals[0]; ++i)
        for (size_t j = 0; j < sizeof limits / sizeof limits[0]; ++j)
            sequence(intervals[i], limits[j]);
    partition();
    puts("clock: OK");
    return 0;
}
