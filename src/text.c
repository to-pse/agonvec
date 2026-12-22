/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Scaling and dot geometry adapted from AGONZONE src/vector_hud.inc
 * and AGONOIDS src/vectorfont.c. */
#include <agonvec/text.h>

bool av_text_prepare(av_text_size *size, const av_display *display, unsigned height)
{
    if (!av_font_init(&size->metrics, height)) return false;
    size->display = *display;
    /* Scale first, then correct the local X separately from the origin. */
    uint8_t h = size->metrics.height;
    size->y[0] = 0;
    size->y[1] = h / 6;
    size->y[2] = h / 3;
    size->y[3] = h / 2;
    size->y[4] = size->metrics.width;
    size->y[5] = size->metrics.advance - 2;
    size->y[6] = h;
    for (unsigned i = 0; i <= AV_FONT_GRID_WIDTH; ++i)
        size->x[i] = av_display_dx(display, size->y[i]);
    return true;
}

static bool move(av_plot_writer *w, int x, int y)
{
    if (w->known && w->x == x && w->y == y) return true;
    return av_plot_absolute(w, AV_PLOT_MOVE, x, y);
}

/* All endpoints, including the corners of a large dot, fit the scaled cell. */
static av_text_result emit(av_plot_writer *w, const av_text_size *size,
                           av_glyph glyph, int x, int y)
{
    av_font_point p;
    av_font_event event;
    if ((unsigned)(x - INT16_MIN) >= (UINT16_MAX + 1u) - size->x[AV_FONT_GRID_WIDTH] ||
        (unsigned)(y - INT16_MIN) >= (UINT16_MAX + 1u) - size->metrics.height)
        return AV_TEXT_RANGE;

    bool down = false;
    while ((event = av_font_next(&glyph, &p)) != AV_FONT_END) {
        if (event == AV_FONT_LIFT) {
            down = false;
            continue;
        }
        int px = x + size->x[p.x], py = y + size->y[p.y];
        if (event == AV_FONT_DOT) {
            if (size->metrics.height >= 32) {
                if (!move(w, px - 1, py - 2) ||
                    !av_plot_relative(w, AV_PLOT_DOT_FILL, size->display.wide ? 1 : 2, 2))
                    return AV_TEXT_FULL;
            } else if (!av_plot_absolute(w, AV_PLOT_PIXEL, px, py)) return AV_TEXT_FULL;
        } else if (down) {
            if (!av_plot_absolute(w, AV_PLOT_DRAW, px, py)) return AV_TEXT_FULL;
        } else if (!move(w, px, py)) return AV_TEXT_FULL;
        down = true;
    }
    return AV_TEXT_OK;
}

av_text_result av_text_glyph(av_plot_writer *w, const av_text_size *size,
                             av_glyph glyph, int x, int y)
{
    if (!glyph) return AV_TEXT_OK;
    av_plot_writer out = *w;
    av_text_result result = emit(&out, size, glyph, x, y);
    if (result == AV_TEXT_OK) *w = out;
    return result;
}

av_text_result av_text_write(av_plot_writer *w, const av_text_size *size,
                             const av_text_layout *layout, const char *text, size_t length)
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
