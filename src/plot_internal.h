/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_PLOT_INTERNAL_H
#define AGONVEC_PLOT_INTERNAL_H

#include <agonvec/plot.h>

/* The caller has reserved the entire command group. */
static inline uint8_t *av_plot_pack(uint8_t *p, uint8_t mode, int x, int y)
{
    *p++ = 25;
    *p++ = mode;
    *p++ = (uint8_t)x;
    *p++ = (uint16_t)x >> 8;
    *p++ = (uint8_t)y;
    *p++ = (uint16_t)y >> 8;
    return p;
}

/* Caller has checked ownership, ID and capacity for the whole group. */
static inline uint8_t *av_plot_pack_call(uint8_t *p, unsigned id)
{
    *p++ = 23;
    *p++ = 0;
    *p++ = 0xa0;
    *p++ = id;
    *p++ = id >> 8;
    *p++ = 1;
    return p;
}

#endif
