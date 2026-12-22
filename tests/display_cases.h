/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_DISPLAY_CASES_H
#define AGONVEC_TEST_DISPLAY_CASES_H

#include <agonvec/display.h>

#ifdef TEST_PLOT
#include <agonvec/plot.h>
#include <string.h>

/* AGONZONE dev/aspect_test.inc: square around (512,240), half-side 64. */
static bool square(const av_display *display, const uint8_t *expected)
{
    uint8_t bytes[30];
    av_plot_writer w;
    if (!av_plot_init(&w, bytes, sizeof bytes)) return false;
    for (int i = 0; i <= 4; ++i) {
        int x = av_display_x(display, 512, (i == 1 || i == 2) ? 64 : -64);
        int y = av_display_y(240, (i == 2 || i == 3) ? 64 : -64);
        if (!av_plot_absolute(&w, i ? AV_PLOT_DRAW : AV_PLOT_MOVE, x, y)) return false;
    }
    return av_plot_size(&w) == sizeof bytes && !memcmp(bytes, expected, sizeof bytes);
}
#endif

static const char *display_cases(void)
{
    av_display normal, wide;
    if (!av_display_init(&normal, AV_ASPECT_4_3) ||
        !av_display_init(&wide, AV_ASPECT_16_9)) return "init";
    if (av_display_init(&wide, AV_ASPECT_UNSET) || av_display_init(&normal, (av_aspect)3) ||
        av_display_aspect(&normal) != AV_ASPECT_4_3 ||
        av_display_aspect(&wide) != AV_ASPECT_16_9) return "profile";
    if (AV_DISPLAY_WIDTH != 640 || AV_DISPLAY_HEIGHT != 480) return "raster";

    static const struct { int offset, corrected; } deltas[] = {
        {0, 0}, {1, 1}, {2, 2}, {3, 2}, {4, 3}, {5, 4}, {6, 5}, {7, 5},
        {38, 29}, {43, 32}, {46, 35}, {320, 240}, {21846, 16385},
        {32766, 24575}, {32767, 24575}
    };
    for (size_t i = 0; i < sizeof deltas / sizeof deltas[0]; ++i) {
        int x = deltas[i].offset, dx = deltas[i].corrected;
        if (av_display_dx(&normal, x) != x || av_display_dx(&normal, -x) != -x ||
            av_display_dx(&wide, x) != dx || av_display_dx(&wide, -x) != -dx)
            return "rounding";
        if (av_display_x(&wide, 320, -x) != 320 - dx ||
            av_display_x(&wide, 320, x) != 320 + dx) return "symmetric";
    }
    if (av_display_dx(&wide, -32768) != -24576 ||
        av_display_x(&normal, -32768, -32768) != -65536) return "negative limit";

    static const struct { int start, extent, center, end; } spans[] = {
        {0, 640, 320, 640}, {0, 480, 240, 480}, {-8, 0, -8, -8},
        {-12, 7, -9, -5}, {639, 1, 639, 640}, {479, 4, 481, 483},
        {-32768, 65535, -1, 32767}, {32767, 65535, 65534, 98302}
    };
    for (size_t i = 0; i < sizeof spans / sizeof spans[0]; ++i) {
        int start = spans[i].start, extent = spans[i].extent;
        if (av_display_anchor(start, extent, AV_ANCHOR_START) != start ||
            av_display_anchor(start, extent, AV_ANCHOR_CENTER) != spans[i].center ||
            av_display_anchor(start, extent, AV_ANCHOR_END) != spans[i].end)
            return "anchor";
    }
    if (av_display_y(0, -1) != -1 || av_display_y(98302, 32767) != 131069 ||
        av_display_x(&wide, 639, 2) != 641 || av_display_x(&wide, 0, -2) != -2)
        return "outside";

    /* AGONZONE vector_hud.inc: first row, RIGHT=632, x=484, advance=15. */
    static const int cells[] = {521, 532, 543, 555, 566, 577, 588, 600, 611, 622};
    for (int i = 0; i < 10; ++i) {
        int offset = 484 + i * 15 - 632;
        if (av_display_x(&normal, 632, offset) != 484 + i * 15 ||
            av_display_x(&wide, 632, offset) != cells[i]) return "origins";
    }
#ifdef TEST_PLOT
    static const uint8_t square43[] = {
        25, 4, 192, 1, 176, 0,  25, 5, 64, 2, 176, 0,  25, 5, 64, 2, 48, 1,
        25, 5, 192, 1, 48, 1,   25, 5, 192, 1, 176, 0
    };
    static const uint8_t square169[] = {
        25, 4, 208, 1, 176, 0,  25, 5, 48, 2, 176, 0,  25, 5, 48, 2, 48, 1,
        25, 5, 208, 1, 48, 1,   25, 5, 208, 1, 176, 0
    };
    if (!square(&normal, square43) || !square(&wide, square169)) return "plot";
#endif
    return NULL;
}

#endif
