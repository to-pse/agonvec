/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../rng_cases.h"
#include <stdio.h>

/* Apply a binary state transition given by the images of the basis bits. */
static uint32_t apply(const uint32_t *map, uint32_t x)
{
    uint32_t result = 0;
    for (; x; x >>= 1, ++map)
        if (x & 1) result ^= *map;
    return result;
}

static uint32_t advance(uint32_t powers[32][32], uint32_t steps)
{
    uint32_t state = 1;
    for (unsigned i = 0; steps; ++i, steps >>= 1)
        if (steps & 1) state = apply(powers[i], state);
    return state;
}

static int full_period(void)
{
    uint32_t powers[32][32];
    for (unsigned i = 0; i < 32; ++i) {
        uint32_t bit = UINT32_C(1) << i;
        av_rng r = {(uint16_t)bit, bit >> 16};
        av_rng_next(&r);
        powers[0][i] = r.x | ((uint32_t)r.y << 16);
    }
    for (unsigned i = 1; i < 32; ++i)
        for (unsigned j = 0; j < 32; ++j)
            powers[i][j] = apply(powers[i - 1], powers[i - 1][j]);
    if (advance(powers, UINT32_MAX) != 1) return 0;
    static const unsigned primes[] = {3, 5, 17, 257, 65537};
    for (unsigned i = 0; i < sizeof primes / sizeof *primes; ++i)
        if (advance(powers, UINT32_MAX / primes[i]) == 1) return 0;
    return 1;
}

int main(void)
{
    const char *error = rng_cases();
    if (!error && !full_period()) error = "period";
    for (unsigned i = 0; !error && i <= UINT16_MAX; ++i) {
        av_rng a, b;
        av_rng_seed(&a, i);
        if (!a.x && !a.y) error = "zero state";
        b = a;
        uint16_t value = av_rng_bounded(&a, i);
        if (value != (uint32_t)av_rng_next(&b) * i / 65536u) error = "limit";
    }
    printf("rng23: %s\n", error ? error : "OK");
    return error != NULL;
}
