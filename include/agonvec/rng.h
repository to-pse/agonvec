/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_RNG_H
#define AGONVEC_RNG_H

#include <stdint.h>

/* Caller-owned stream. Seed before use; a copy continues the same sequence. */
typedef struct {
    uint16_t x, y;
} av_rng;

/* All 16-bit seeds, including zero, select distinct starting states. */
void av_rng_seed(av_rng *rng, uint16_t seed);
uint16_t av_rng_next(av_rng *rng);

/* One draw, scaled to [0, limit) by multiply-high. Slightly biased for
 * non-powers of two. A zero limit consumes a draw and returns zero. */
uint16_t av_rng_bounded(av_rng *rng, uint16_t limit);

#endif
