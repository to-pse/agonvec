/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_RNG_CASES_H
#define AGONVEC_TEST_RNG_CASES_H

#include <agonvec/rng.h>
#include <stddef.h>

static const char *rng_cases(void)
{
    /* Fixed vectors from an independent integer model, including the state
     * after seeding and the checksum and state after 4096 draws. */
    static const struct {
        uint16_t seed, x, y, first[6], sum, end_x, end_y;
    } cases[] = {
        {0, 0x0ff0, 0x37b1, {0x0f55,0x194c,0x7e00,0x0533,0x6947,0x5208}, 0x9653,0xba6b,0x2ea6},
        {1, 0x1f80, 0x12bc, {0xb181,0xc4a6,0x9b2f,0x1e57,0x3e83,0xb6b2}, 0xb3ef,0x68fd,0xf4b7},
        {42, 0xd3fa, 0x5a92, {0xd10c,0x1e3b,0x5228,0x6a92,0xd4ab,0xf744}, 0x93f6,0x2de4,0xbe86},
        {65535, 0x7e42, 0x340a, {0x43e4,0x45f0,0x2f82,0xd670,0x37af,0xf34d}, 0xfd4b,0x4687,0xad91}
    };
    av_rng a, b;
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        av_rng_seed(&a, cases[i].seed);
        if (a.x != cases[i].x || a.y != cases[i].y) return "seed";
        uint16_t sum = 0;
        for (unsigned j = 0; j < 4096; ++j) {
            uint16_t value = av_rng_next(&a);
            if (j < 6 && value != cases[i].first[j]) return "sequence";
            sum += value;
        }
        if (sum != cases[i].sum || a.x != cases[i].end_x || a.y != cases[i].end_y)
            return "long sequence";
    }

    static const uint16_t limits[] = {
        0, 1, 2, 3, 100, 255, 256, 257, 360, 401, 1001, 32768, 32769, 65280, 65535
    };
    av_rng_seed(&a, 42);
    av_rng_seed(&b, 42);
    for (unsigned j = 0; j < 64; ++j) {
        for (unsigned i = 0; i < sizeof limits / sizeof *limits; ++i) {
            uint16_t n = limits[i];
            uint16_t value = av_rng_bounded(&a, n);
            uint16_t raw = av_rng_next(&b);
            if (a.x != b.x || a.y != b.y) return "draw count";
            if (n && value >= n) return "range";
            if (value != ((uint32_t)raw * n >> 16)) return "scaling";
        }
    }
    /* Preimages of raw outputs 0 and 65535, including the wide product carry. */
    for (unsigned i = 1; i < sizeof limits / sizeof *limits; ++i) {
        a = (av_rng){0x6c8f, 1};
        b = (av_rng){0x6d8e, 1};
        if (av_rng_bounded(&a, limits[i]) != 0 ||
            av_rng_bounded(&b, limits[i]) != limits[i] - 1) return "endpoints";
    }
    return NULL;
}

#endif
