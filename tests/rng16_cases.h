/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_RNG16_CASES_H
#define AGONVEC_TEST_RNG16_CASES_H

#include <agonvec/rng16.h>
#include <stddef.h>

/* AGONZONE Z15b, panorama.inc:bg_random, with an explicit input word. */
static uint16_t zone_step(unsigned x)
{
    x ^= (x << 7) & 0xffffu;
    x ^= x >> 9;
    x ^= (x << 8) & 0xffffu;
    return (uint16_t)x;
}

static const char *rng16_cases(void)
{
    uint16_t zero = 0;
    if (av_rng16_next(&zero) || zero) return "rng16 zero";

    /* Interleave two adjacent words and check the untouched neighbour. */
    static const uint16_t draws[][2] = {
        {0x3520, 0x29e2}, {0xd772, 0x568e}, {0x2b45, 0x9786},
        {0x0881, 0xf8ac}, {0x6d25, 0x55fb}, {0x25da, 0x872f}
    };
    uint16_t states[] = {42, 0xc807, 0xa55a};
    for (unsigned i = 0; i < sizeof draws / sizeof *draws; ++i) {
        for (unsigned j = 0; j < 2; ++j) {
            uint16_t other = states[1 - j];
            uint16_t value = av_rng16_next(&states[j]);
            if (value != draws[i][j] || states[j] != value) return "rng16 sequence";
            if (states[1 - j] != other || states[2] != 0xa55a) return "rng16 storage";
        }
    }

    uint16_t input = 0;
    do {
        uint16_t state = input;
        uint16_t expected = zone_step(input);
        if (av_rng16_next(&state) != expected || state != expected) return "rng16 step";
    } while (++input);
    return NULL;
}

#endif
