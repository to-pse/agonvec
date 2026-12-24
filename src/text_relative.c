/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/text_relative.h>
#include "text_internal.h"

av_text_result av_text_glyph_relative(av_plot_writer *w, const av_text_size *size,
                                      av_glyph glyph)
{
    if (!glyph) return AV_TEXT_OK;
    if (w->known && !av_text_fits(size, w->x, w->y))
        return glyph == av_font_lookup(' ') ? AV_TEXT_OK : AV_TEXT_RANGE;
    av_plot_writer out = *w;
    av_text_result result = av_text_program(&out, size, glyph);
    if (result != AV_TEXT_OK || out.next == w->next) return result;
    if (w->known) {
        w->x += out.x;
        w->y += out.y;
    }
    w->next = out.next;
    return AV_TEXT_OK;
}

static av_text_result cell(av_plot_writer *w, const av_text_size *size,
                           av_glyph glyph, int x, int y)
{
    if (!av_text_fits(size, x, y)) return AV_TEXT_RANGE;
    if (!av_plot_absolute(w, AV_PLOT_MOVE, x, y)) return AV_TEXT_FULL;
    av_text_result result = av_text_program(w, size, glyph);
    if (result == AV_TEXT_OK) {
        w->x += x;
        w->y += y;
    }
    return result;
}

av_text_result av_text_write_relative(av_plot_writer *w, const av_text_size *size,
                                      const av_text_layout *layout, const char *text, size_t length)
{
    return av_text_line(w, size, layout, text, length, cell);
}
