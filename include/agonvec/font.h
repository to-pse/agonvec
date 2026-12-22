/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_FONT_H
#define AGONVEC_FONT_H

#include <agonvec/display.h>
#include <stddef.h>

enum {
    AV_FONT_GRID_WIDTH = 4, AV_FONT_GRID_HEIGHT = 6,
    AV_FONT_MIN_HEIGHT = 6, AV_FONT_MAX_HEIGHT = 72, AV_FONT_MAX_LENGTH = 255
};

/* A borrowed cursor. Its byte representation is private to the font. */
typedef const uint8_t *av_glyph;
typedef struct { uint8_t x, y; } av_font_point;
typedef enum { AV_FONT_END, AV_FONT_LIFT, AV_FONT_DOT, AV_FONT_POINT } av_font_event;

/* NULL for a missing character. Space is present and immediately ends. */
av_glyph av_font_lookup(char character);

/* Pass a non-null cursor from lookup. Only POINT and DOT write a point.
 * The first POINT and the first after LIFT start a new stroke. */
static inline av_font_event av_font_next(av_glyph *cursor, av_font_point *point)
{
    uint8_t code = **cursor;
    if (code == 0xff) return AV_FONT_END;
    ++*cursor;
    if (code == 0xfe) return AV_FONT_LIFT;
    point->x = code & 7;
    point->y = code >> 4;
    return code & 8 ? AV_FONT_DOT : AV_FONT_POINT;
}

typedef struct { uint8_t height, width, advance; } av_font_metrics;
typedef struct { uint16_t width; uint8_t height; } av_font_extent;

/* Pass non-null pointers. Initialize once per height. Unsupported heights
 * or lengths leave outputs unchanged. Length counts all cells, including
 * spaces and missing glyphs. Empty text measures 0 by 0. */
bool av_font_init(av_font_metrics *metrics, unsigned height);
bool av_font_measure(const av_font_metrics *metrics, size_t length, av_font_extent *out);

/* Logical origin relative to an anchor on either axis. END on Y aligns
 * the baseline. Use the measured extent before any aspect correction. */
static inline int av_font_offset(int extent, av_anchor alignment)
{
    return -av_display_anchor(0, extent, alignment);
}

/* Logical distance from the text origin. Index must be below the length. */
static inline uint16_t av_font_cell_x(const av_font_metrics *metrics, uint8_t index)
{
    return index * metrics->advance;
}

#endif
