/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_PLOT_H
#define AGONVEC_PLOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *next, *end, *data;
    int x, y;  /* meaningful only while known */
    bool known;
} av_plot_writer;

/* The two dot operations use the same absolute/relative mode bit as lines. */
typedef enum {
    AV_PLOT_MOVE, AV_PLOT_DRAW, AV_PLOT_PIXEL = 0x41, AV_PLOT_DOT_FILL = 0x61
} av_plot_op;
typedef enum { AV_PLOT_DIRECTED, AV_PLOT_REVERSIBLE } av_plot_order;

/* The buffer must be a separate writable span, even for zero capacity.
 * All pointer differences must fit ptrdiff_t. Failure leaves w unchanged. */
static inline bool av_plot_init(av_plot_writer *w, uint8_t *data, size_t capacity)
{
    if (!w || !data || capacity > PTRDIFF_MAX) return false;
    w->data = w->next = data;
    w->end = data + capacity;
    w->known = false;
    return true;
}

static inline size_t av_plot_size(const av_plot_writer *w)
{
    return (size_t)(w->next - w->data);
}

/* Reuse storage only after the caller has submitted all bytes in order. */
static inline void av_plot_reuse(av_plot_writer *w)
{
    w->next = w->data;
}

static inline void av_plot_invalidate(av_plot_writer *w)
{
    w->known = false;
}

static inline void av_plot_reset(av_plot_writer *w)
{
    av_plot_reuse(w);
    av_plot_invalidate(w);
}

/* Pass signed 16-bit coordinates/deltas in native ints and only the listed
 * enum values. Insufficient space returns false without changing bytes or
 * state. Relative PLOT leaves an unknown or out-of-range position unknown. */
bool av_plot_absolute(av_plot_writer *w, av_plot_op op, int x, int y);
bool av_plot_relative(av_plot_writer *w, av_plot_op op, int dx, int dy);

/* Only REVERSIBLE may start at B instead of A. The pen then ends at A. */
bool av_plot_line(av_plot_writer *w, int ax, int ay, int bx, int by,
                  av_plot_order order);

#endif
