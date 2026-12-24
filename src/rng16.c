/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/rng16.h>

uint16_t av_rng16_next(uint16_t *state)
{
    uint16_t x = *state;
    x ^= (uint16_t)((unsigned)x << 7);
    x ^= x >> 9;
    x ^= (uint16_t)((unsigned)x << 8);
    *state = x;
    return x;
}
