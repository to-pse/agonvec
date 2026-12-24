/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_RNG16_H
#define AGONVEC_RNG16_H

#include <stdint.h>

/* Advance the caller's word by one xorshift16(7,9,8) step and return
 * the new word. No seed adjustment or warm-up; zero stays zero. */
uint16_t av_rng16_next(uint16_t *state);

#endif
