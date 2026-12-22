/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_PLOT_CASES_H
#define AGONVEC_TEST_PLOT_CASES_H

#include <agonvec/plot.h>
#include <string.h>

/* Fixed protocol examples, independent of the encoder under test. */
static const char *plot_cases(void)
{
#define STRINGIFY_LINE(n) #n
#define TEST_LINE(n) STRINGIFY_LINE(n)
#define REQUIRE(expr) do { if (!(expr)) return "plot_cases.h:" TEST_LINE(__LINE__); } while (0)
#define PEN(px, py) (w.known && w.x == (px) && w.y == (py))
    uint8_t bytes[26], before[26];
    uint8_t *data = bytes + 1;
    av_plot_writer w;
    memset(bytes, 0xA5, sizeof bytes);
    REQUIRE(av_plot_init(&w, data, 24));
    REQUIRE(!av_plot_size(&w) && !w.known && w.data == data);

    static const uint8_t dots[] = {
        25, 0x45, 255, 255, 7, 0, 25, 0x41, 2, 0, 253, 255,
        25, 4, 10, 0, 20, 0, 25, 0x61, 1, 0, 2, 0
    };
    REQUIRE(av_plot_absolute(&w, AV_PLOT_PIXEL, -1, 7) && PEN(-1, 7));
    REQUIRE(av_plot_relative(&w, AV_PLOT_PIXEL, 2, -3) && PEN(1, 4));
    REQUIRE(av_plot_absolute(&w, AV_PLOT_MOVE, 10, 20));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DOT_FILL, 1, 2) && PEN(11, 22));
    REQUIRE(!av_plot_relative(&w, AV_PLOT_DOT_FILL, 2, 2) && PEN(11, 22));
    REQUIRE(av_plot_size(&w) == sizeof dots && !memcmp(data, dots, sizeof dots));
    av_plot_reuse(&w);
    REQUIRE(av_plot_absolute(&w, AV_PLOT_DOT_FILL, 13, 24) && PEN(13, 24));
    REQUIRE(av_plot_size(&w) == 6 && data[1] == 0x65 && data[2] == 13 && data[4] == 24);
    av_plot_reset(&w);

    /* AGONOIDS: first three points of rock_geometry_0[0], via upload(). */
    static const uint8_t rock[] = {
        25, 0, 28, 0, 0, 0,  25, 1, 248, 255, 14, 0,  25, 1, 242, 255, 5, 0
    };
    REQUIRE(av_plot_relative(&w, AV_PLOT_MOVE, 28, 0) && !w.known);
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, -8, 14) && !w.known);
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, -14, 5) && !w.known);
    REQUIRE(av_plot_size(&w) == sizeof rock && !memcmp(data, rock, sizeof rock));
    memcpy(before, bytes, sizeof bytes);
    REQUIRE(!av_plot_line(&w, 6, 19, 3, 5, AV_PLOT_REVERSIBLE));
    REQUIRE(!w.known && av_plot_size(&w) == 18 && !memcmp(bytes, before, sizeof bytes));

    /* AGONZONE: start of glass_source. The third edge is supplied backwards. */
    static const uint8_t glass[] = {
        25, 4, 28, 1, 1, 1,  25, 5, 64, 1, 22, 1,
        25, 5, 103, 1, 244, 0,  25, 5, 77, 1, 211, 0
    };
    av_plot_reset(&w);
    REQUIRE(av_plot_line(&w, 284, 257, 320, 278, AV_PLOT_REVERSIBLE));
    REQUIRE(av_plot_size(&w) == 12 && PEN(320, 278));
    REQUIRE(av_plot_line(&w, 320, 278, 359, 244, AV_PLOT_DIRECTED));
    REQUIRE(av_plot_size(&w) == 18 && PEN(359, 244));
    REQUIRE(av_plot_line(&w, 333, 211, 359, 244, AV_PLOT_REVERSIBLE));
    REQUIRE(PEN(333, 211) && av_plot_size(&w) == sizeof glass);
    REQUIRE(!memcmp(data, glass, sizeof glass));
    REQUIRE(bytes[0] == 0xA5 && bytes[25] == 0xA5);

    av_plot_reuse(&w);
    REQUIRE(!av_plot_size(&w) && PEN(333, 211));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, -334, -212) && PEN(-1, -1));
    REQUIRE(av_plot_relative(&w, AV_PLOT_MOVE, 1, 1) && PEN(0, 0));
    REQUIRE(av_plot_line(&w, 1, 2, 0, 0, AV_PLOT_DIRECTED) && PEN(0, 0));
    static const uint8_t directed[] = {
        25, 1, 178, 254, 44, 255,  25, 0, 1, 0, 1, 0,
        25, 4, 1, 0, 2, 0,  25, 5, 0, 0, 0, 0
    };
    REQUIRE(av_plot_size(&w) == 24 && !memcmp(data, directed, sizeof directed));

    av_plot_reset(&w);
    REQUIRE(!w.known && !av_plot_size(&w));
    REQUIRE(av_plot_absolute(&w, AV_PLOT_MOVE, INT16_MIN, INT16_MAX));
    REQUIRE(PEN(INT16_MIN, INT16_MAX));
    REQUIRE(av_plot_absolute(&w, AV_PLOT_DRAW, INT16_MAX, INT16_MIN));
    REQUIRE(PEN(INT16_MAX, INT16_MIN));
    REQUIRE(av_plot_relative(&w, AV_PLOT_MOVE, INT16_MIN, INT16_MAX) && PEN(-1, -1));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, INT16_MAX, INT16_MIN) && !w.known);
    static const uint8_t extremes[] = {
        25, 4, 0, 128, 255, 127,  25, 5, 255, 127, 0, 128,
        25, 0, 0, 128, 255, 127,  25, 1, 255, 127, 0, 128
    };
    REQUIRE(!memcmp(data, extremes, sizeof extremes));
    av_plot_reuse(&w);
    REQUIRE(av_plot_absolute(&w, AV_PLOT_MOVE, 32766, -32767));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, 1, -1) && PEN(INT16_MAX, INT16_MIN));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, 1, 0) && !w.known);
    REQUIRE(av_plot_relative(&w, AV_PLOT_MOVE, -1, 0) && !w.known);
    av_plot_reuse(&w);
    REQUIRE(av_plot_absolute(&w, AV_PLOT_MOVE, INT16_MIN, 0));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, INT16_MIN, 0) && !w.known);
    REQUIRE(av_plot_absolute(&w, AV_PLOT_MOVE, 0, INT16_MAX));
    REQUIRE(av_plot_relative(&w, AV_PLOT_DRAW, 0, INT16_MAX) && !w.known);

    REQUIRE(av_plot_init(&w, data, 17));
    REQUIRE(av_plot_absolute(&w, AV_PLOT_MOVE, -3, 5));
    memcpy(before, bytes, sizeof bytes);
    REQUIRE(!av_plot_line(&w, 1, 2, -3, 5, AV_PLOT_DIRECTED));
    REQUIRE(PEN(-3, 5) && av_plot_size(&w) == 6 && !memcmp(bytes, before, sizeof bytes));
    REQUIRE(av_plot_line(&w, -3, 5, 7, 8, AV_PLOT_REVERSIBLE));
    memcpy(before, bytes, sizeof bytes);
    REQUIRE(!av_plot_line(&w, 7, 8, 1, 1, AV_PLOT_REVERSIBLE));
    REQUIRE(!av_plot_absolute(&w, AV_PLOT_DRAW, 0, 0));
    REQUIRE(!av_plot_relative(&w, AV_PLOT_MOVE, 1, -1));
    REQUIRE(PEN(7, 8) && av_plot_size(&w) == 12 && !memcmp(bytes, before, sizeof bytes));
    av_plot_reuse(&w);
    REQUIRE(av_plot_line(&w, 7, 8, 1, 1, AV_PLOT_REVERSIBLE));
    REQUIRE(PEN(1, 1) && av_plot_size(&w) == 6 && data[1] == 5);
    av_plot_invalidate(&w);
    REQUIRE(!w.known && av_plot_size(&w) == 6);
    REQUIRE(!av_plot_line(&w, 1, 1, 2, 2, AV_PLOT_REVERSIBLE));
    REQUIRE(!w.known && av_plot_size(&w) == 6);
    av_plot_reuse(&w);
    REQUIRE(av_plot_line(&w, 1, 1, 2, 2, AV_PLOT_REVERSIBLE));
    REQUIRE(PEN(2, 2) && av_plot_size(&w) == 12 && data[1] == 4);
    av_plot_reuse(&w);
    /* A matching X is insufficient at either end. */
    REQUIRE(av_plot_line(&w, 2, 258, 2, -254, AV_PLOT_REVERSIBLE));
    REQUIRE(PEN(2, -254) && av_plot_size(&w) == 12 && data[1] == 4);
    av_plot_reuse(&w);
    REQUIRE(av_plot_line(&w, 2, 258, 2, -254, AV_PLOT_REVERSIBLE));
    REQUIRE(PEN(2, 258) && av_plot_size(&w) == 6 && data[1] == 5);
    REQUIRE(bytes[0] == 0xA5 && bytes[25] == 0xA5);
#undef PEN
#undef REQUIRE
#undef TEST_LINE
#undef STRINGIFY_LINE
    return NULL;
}

#endif
