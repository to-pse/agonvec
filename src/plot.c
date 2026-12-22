/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * PLOT encoding and pen continuation adapted from AGONOIDS src/main.c
 * and AGONZONE src/plot.inc. */
#include "plot_internal.h"
#include <limits.h>

_Static_assert(INT_MAX >= 2 * (long)INT16_MAX - INT16_MIN, "PLOT needs wider coordinate sums");

bool av_plot_absolute(av_plot_writer *w, av_plot_op op, int x, int y)
{
    if ((size_t)(w->end - w->next) < 6) return false;
    w->next = av_plot_pack(w->next, 4 + op, x, y);
    w->x = x;
    w->y = y;
    w->known = true;
    return true;
}

bool av_plot_relative(av_plot_writer *w, av_plot_op op, int dx, int dy)
{
    if ((size_t)(w->end - w->next) < 6) return false;
    w->next = av_plot_pack(w->next, op, dx, dy);
    if (w->known) {
        int x = w->x + dx, y = w->y + dy;
        /* Never infer a wrapped position when the cursor leaves PLOT range. */
        if ((unsigned)(x - INT16_MIN) > UINT16_MAX || (unsigned)(y - INT16_MIN) > UINT16_MAX)
            w->known = false;
        else {
            w->x = x;
            w->y = y;
        }
    }
    return true;
}

bool av_plot_line(av_plot_writer *w, int ax, int ay, int bx, int by,
                  av_plot_order order)
{
    bool move = true;
    if (w->known) {
        if (w->x == ax && w->y == ay) {
            move = false;
        } else if (order == AV_PLOT_REVERSIBLE && w->x == bx && w->y == by) {
            bx = ax;
            by = ay;
            move = false;
        }
    }
    uint8_t *p = w->next;
    if ((size_t)(w->end - p) < (move ? 12 : 6)) return false;
    if (move) p = av_plot_pack(p, 4, ax, ay);
    w->next = av_plot_pack(p, 5, bx, by);
    w->x = bx;
    w->y = by;
    w->known = true;
    return true;
}
