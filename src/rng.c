/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host reference for rng_adl.asm. Two-word xorshift with sum output,
 * after Marsaglia and Vigna; 16-bit parameters chosen for agonvec. */
#include <agonvec/rng.h>

uint16_t av_rng_next(av_rng *rng)
{
    uint16_t t = rng->x ^ ((unsigned)rng->x << 8);
    uint16_t y = rng->y;
    rng->x = y;
    rng->y = y ^ (y >> 9) ^ t ^ (t >> 3);
    return y + rng->y;
}

void av_rng_seed(av_rng *rng, uint16_t seed)
{
    rng->x = seed;
    rng->y = 0x9e37;
    /* Spread nearby seeds before exposing the first pair of draws. */
    for (unsigned i = 0; i < 7; ++i) av_rng_next(rng);
}

uint16_t av_rng_bounded(av_rng *rng, uint16_t limit)
{
    return ((uint32_t)av_rng_next(rng) * limit) >> 16;
}
