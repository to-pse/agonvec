/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Scaling and dot geometry adapted from AGONZONE src/vector_hud.inc
 * and AGONOIDS src/vectorfont.c. */
#include "text_internal.h"
#include "plot_internal.h"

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
    if (!av_text_fits(size, x, y)) return AV_TEXT_RANGE;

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
    return av_text_line(w, size, layout, text, length, emit);
}

#if defined(AGONVEC_TEXT_RELATIVE) || defined(AGONVEC_TEXT_RESIDENT)
/* Compile at the origin with no MOVE suppression at entry, then convert
 * only this glyph in place. Local endpoints fit one byte. DOT_FILL is
 * already relative and leaves the pen at the bottom right. */
av_text_result av_text_program(av_plot_writer *w, const av_text_size *size, av_glyph glyph)
{
    uint8_t *p = w->next;
    av_plot_invalidate(w);
    av_text_result result = emit(w, size, glyph, 0, 0);
    if (result != AV_TEXT_OK) return result;
    int x = 0, y = 0;
    for (; p < w->next; p += 6) {
        if (p[1] == AV_PLOT_DOT_FILL) {
            x += p[2];
            y += p[4];
        } else {
            int nx = p[2], ny = p[4];
            av_plot_pack(p, p[1] - 4, nx - x, ny - y);
            x = nx;
            y = ny;
        }
    }
    return AV_TEXT_OK;
}
#endif
