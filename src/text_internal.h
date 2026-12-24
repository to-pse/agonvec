/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEXT_INTERNAL_H
#define AGONVEC_TEXT_INTERNAL_H

#include <agonvec/text.h>

static inline bool av_text_fits(const av_text_size *size, int x, int y)
{
    return (unsigned)(x - INT16_MIN) < (UINT16_MAX + 1u) - size->x[AV_FONT_GRID_WIDTH] &&
           (unsigned)(y - INT16_MIN) < (UINT16_MAX + 1u) - size->metrics.height;
}

#if defined(AGONVEC_TEXT_RELATIVE) || defined(AGONVEC_TEXT_RESIDENT)
/* Scratch writer only: returns the local endpoint, not the playback pen.
 * Pass a non-null glyph. Discard the scratch state on failure. */
av_text_result av_text_program(av_plot_writer *w, const av_text_size *size, av_glyph glyph);
#endif

/* Specialize the same traversal for either cell emitter. */
typedef av_text_result av_text_cell(av_plot_writer *, const av_text_size *, av_glyph, int, int);

static inline __attribute__((always_inline))
av_text_result av_text_line(av_plot_writer *w, const av_text_size *size,
                            const av_text_layout *layout, const char *text, size_t length,
                            av_text_cell *emit)
{
    av_font_extent extent;
    if (!av_font_measure(&size->metrics, length, &extent)) return AV_TEXT_RANGE;
    int dx = layout->dx + av_font_offset(extent.width, layout->horizontal);
    int y = av_display_y(layout->y, av_font_offset(extent.height, layout->vertical));
    av_plot_writer out = *w;
    for (; length; --length, dx += size->metrics.advance) {
        char c = *text++;
        if (c == ' ' || (layout->policy == AV_TEXT_SKIP_EXTRA && (c == ',' || c == ';')))
            continue;
        av_glyph glyph = av_font_lookup(c);
        if (!glyph) {
            if (layout->policy != AV_TEXT_QUESTION) continue;
            glyph = av_font_lookup('?');
        }
        if ((unsigned)(dx - INT16_MIN) > UINT16_MAX) return AV_TEXT_RANGE;
        int x = av_display_x(&size->display, layout->x, dx);
        av_text_result result = emit(&out, size, glyph, x, y);
        if (result != AV_TEXT_OK) return result;
    }
    *w = out;
    return AV_TEXT_OK;
}

#ifdef AGONVEC_TEXT_RESIDENT
#include <agonvec/text_fields.h>
av_text_result av_text_resident_write(av_plot_writer *w, const av_text_field *field,
                                      const av_text_layout *layout, const char *text, size_t length);
#endif

#endif
