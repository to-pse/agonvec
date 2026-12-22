/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_DISPLAY_H
#define AGONVEC_DISPLAY_H

#include <agonvec/config.h>
#include <stdbool.h>
#include <stdint.h>

/* Both profiles share the raster. Only the local X scale varies. */
enum { AV_DISPLAY_WIDTH = 640, AV_DISPLAY_HEIGHT = 480 };
typedef struct { bool wide; } av_display;
typedef enum { AV_ANCHOR_START, AV_ANCHOR_CENTER, AV_ANCHOR_END } av_anchor;

/* Resolve once. Failure leaves the previous profile unchanged. */
bool av_display_init(av_display *display, av_aspect aspect);

static inline av_aspect av_display_aspect(const av_display *display)
{
    return display->wide ? AV_ASPECT_16_9 : AV_ASPECT_4_3;
}

/* Local offsets are signed 16-bit values passed as native ints.
 * AGONZONE aspect_dx: round 3/4 to nearest, ties away from zero.
 * For magnitude m, subtract floor((m + 1) / 4). In this input range
 * the unsigned comparison identifies negative dx without a signed helper. */
static inline int av_display_dx(const av_display *display, int dx)
{
    if (!display->wide) return dx;
    if ((unsigned)dx > INT16_MAX) return dx + (int)((unsigned)(1 - dx) >> 2);
    return dx - (int)((unsigned)(dx + 1) >> 2);
}

static inline int av_display_dy(int dy)
{
    return dy;
}

/* Either axis: left/top, center or right/bottom of [start, start+extent).
 * start: signed 16-bit; extent: 0..65535. END is the exclusive boundary. */
static inline int av_display_anchor(int start, int extent, av_anchor alignment)
{
    if (alignment == AV_ANCHOR_START) return start;
    if (alignment == AV_ANCHOR_CENTER) return start + (int)((unsigned)extent >> 1);
    return start + extent;
}

/* Anchor in raster units, offset in logical units. No clipping. */
static inline int av_display_x(const av_display *display, int anchor, int dx)
{
    return anchor + av_display_dx(display, dx);
}

static inline int av_display_y(int anchor, int dy)
{
    return anchor + av_display_dy(dy);
}

#endif
