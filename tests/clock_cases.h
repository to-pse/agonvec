/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_CLOCK_CASES_H
#define AGONVEC_TEST_CLOCK_CASES_H

#include <agonvec/clock.h>
#include <stddef.h>

static const char *clock_cases(void)
{
    /* Keep the inline interval checks live in the optimized target build. */
    volatile av_tick origin = AV_TICK_MAX - 899;
    av_tick start = origin;
    if (av_elapsed(start, start) || av_elapsed(0, AV_TICK_MAX) != 1 ||
        av_elapsed(0x800000u, 0x7fffffu) != 1 ||
        av_elapsed(0, 1) != AV_TICK_MAX) return "elapsed";
    if (av_expired(899, start, 1800) || av_remaining(899, start, 1800) != 1 ||
        !av_expired(900, start, 1800) || av_remaining(900, start, 1800) ||
        !av_expired(901, start, 1800) || av_remaining(901, start, 1800)) return "timeout";
    av_restart(&start, 900);
    if (av_expired(900, start, 1800) || av_remaining(900, start, 1800) != 1800 ||
        !av_expired(900, start, 0) || !av_expired(899, start, AV_TICK_MAX) ||
        av_remaining(898, start, AV_TICK_MAX) != 1) return "restart";

    av_clock a, b;
    if (!av_clock_init(&a, AV_TICK_MAX - 1, 2, 8) ||
        !av_clock_init(&b, 0, 20, 3) ||
        av_clock_init(NULL, 0, 1, 1) || av_clock_init(&a, 0, 0, 8) ||
        av_clock_init(&a, 0, 256, 8) || av_clock_init(&a, 0, 2, 0) ||
        av_clock_init(&a, 0, 2, 256)) return "init";
    if (av_clock_advance(&a, AV_TICK_MAX) || a.phase != 1 ||
        av_clock_advance(&a, 0) != 1 || a.phase || a.limited ||
        av_clock_advance(&a, 17) != 8 || a.phase != 1 || a.limited ||
        av_clock_advance(&a, 35) != 8 || a.phase != 1 || !a.limited ||
        av_clock_advance(&a, 35) || a.limited || a.phase != 1 ||
        av_clock_advance(&a, 36) != 1 || a.phase) return "two ticks";
    if (av_clock_advance(&b, 47) != 2 || b.phase != 7 || b.limited ||
        av_clock_advance(&b, 120) != 3 || b.phase || !b.limited ||
        av_clock_advance(&b, 139) || b.phase != 19 ||
        av_clock_advance(&b, 140) != 1 || b.phase) return "interval";
    if (av_clock_advance(&a, 37) || av_clock_advance(&a, 36) != 8 ||
        !a.limited || a.phase) return "full delta";
    av_clock_reset(&a, 0x7fffffu);
    if (av_clock_advance(&a, 0x800000u) || a.phase != 1) return "sign bit";
    av_clock_pause(&a);
    av_clock_pause(&a);
    if (av_clock_advance(&a, 2) || a.phase != 1 || a.limited ||
        av_clock_advance(&b, 160) != 1) return "pause";
    av_clock_resume(&a, AV_TICK_MAX);
    av_clock_resume(&a, 0);
    if (av_clock_advance(&a, 0) != 1 || a.phase || a.limited) return "resume";
    av_clock_pause(&a);
    av_clock_reset(&a, 50);
    if (!a.paused || av_clock_advance(&a, 100)) return "paused reset";
    av_clock_resume(&a, 100);
    if (av_clock_advance(&a, 101) || a.phase != 1) return "resume phase";
    av_clock_reset(&a, 101);
    if (a.phase || a.limited || av_clock_advance(&a, 102)) return "reset";
    if (!av_clock_init(&a, 0, 2, 255) ||
        av_clock_advance(&a, 254) != 127 || av_clock_advance(&a, 509) != 127 ||
        a.phase != 1 || av_clock_advance(&a, 1019) != 255 || a.limited ||
        av_clock_advance(&a, 1530) != 255 || !a.limited || a.phase) return "byte boundary";
    if (!av_clock_init(&a, 1, 255, 255) || av_clock_advance(&a, 0) != 255 ||
        !a.limited || a.phase || av_clock_advance(&a, 254) ||
        av_clock_advance(&a, 253) != 255 || !a.limited || a.phase != 254 ||
        av_clock_advance(&a, 254) != 1 || a.limited || a.phase) return "max interval";
    av_clock_pause(&a);
    av_clock_resume(&a, 0xfffffeu);
    if (av_clock_advance(&a, 0) || a.phase != 2 || a.limited) return "paused wrap";
    if (!av_clock_init(&a, 0, 1, 1) || av_clock_advance(&a, AV_TICK_MAX) != 1 ||
        !a.limited || a.phase || av_clock_advance(&a, 0) != 1 || a.limited) return "one tick";
    return NULL;
}

#endif
