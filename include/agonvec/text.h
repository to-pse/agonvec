/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEXT_H
#define AGONVEC_TEXT_H

#include <agonvec/font.h>
#include <agonvec/plot.h>

enum { AV_TEXT_MAX_GLYPH_BYTES = 17 * 6 };

typedef struct {
    av_font_metrics metrics;
    av_display display;
    uint8_t x[AV_FONT_GRID_WIDTH + 1], y[AV_FONT_GRID_HEIGHT + 1];
} av_text_size;

typedef enum {
    AV_TEXT_SKIP, AV_TEXT_QUESTION, AV_TEXT_SKIP_EXTRA  /* skip missing and ,; */
} av_text_policy;

typedef struct {
    int x, y;  /* fixed raster anchor */
    int dx;    /* logical displacement of the alignment point from x */
    av_anchor horizontal, vertical;
    av_text_policy policy;
} av_text_layout;

typedef enum { AV_TEXT_OK, AV_TEXT_FULL, AV_TEXT_RANGE } av_text_result;

/* Prepare once per height and aspect. Invalid heights leave size unchanged. */
bool av_text_prepare(av_text_size *size, const av_display *display, unsigned height);

/* Each append commits the entire call or preserves the previous list and
 * pen. Unused buffer bytes may change. Supply signed 16-bit positions.
 * A glyph takes a raster origin and a lookup result (NULL means skip). */
av_text_result av_text_glyph(av_plot_writer *w, const av_text_size *size,
                             av_glyph glyph, int x, int y);

/* Explicit byte count, including blanks. Align before aspect correction.
 * RANGE rejects excessive length, invalid local origins or cells extending
 * beyond signed PLOT coordinates. FULL means insufficient writer space. */
av_text_result av_text_write(av_plot_writer *w, const av_text_size *size,
                             const av_text_layout *layout, const char *text, size_t length);

#endif
