/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "../font_cases.h"
#include "font_paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static void glyphs(void)
{
    for (unsigned c = 0; c < 256; ++c) {
        av_glyph g = av_font_lookup((char)c);
        CHECK(paths[c] ? matches(g, paths[c]) : !g);
    }
    av_glyph a = av_font_lookup('A'), b = a;
    av_font_point point;
    CHECK(av_font_next(&a, &point) == AV_FONT_POINT);
    CHECK(matches(b, paths['A']) && matches(a, "20 46/14 34"));
}

static void spacing(void)
{
    av_font_metrics hud, title;
    av_font_extent e;
    CHECK(av_font_init(&hud, 12) && av_font_init(&title, 48));
    CHECK(av_font_measure(&title, strlen("AGONOIDS"), &e) && e.width == 326);
    const char *text = " A# ";
    CHECK(av_font_measure(&hud, strlen(text), &e) && e.width == 44 && e.height == 12);
    for (int replace = 0; replace <= 1; ++replace) {
        int visible = 0;
        for (uint8_t i = 0; text[i]; ++i) {
            av_glyph g = av_font_lookup(text[i]);
            if (!g && replace) g = av_font_lookup('?');
            if (!g || text[i] == ' ') continue;
            CHECK(av_font_cell_x(&hud, i) == (visible ? 24 : 12));
            CHECK(matches(g, paths[visible ? '?' : 'A']));
            ++visible;
        }
        CHECK(visible == 1 + replace);
    }
    CHECK(av_font_measure(&hud, 4, &e) && e.width == 44);
    CHECK(av_font_measure(&title, 4, &e) && e.width == 158);
}

static void dimensions(void)
{
    av_font_metrics m;
    av_font_extent e;
    CHECK(!av_font_init(&m, 0) && !av_font_init(&m, (unsigned)-1));
    for (int h = 6; h <= 72; ++h) {
        CHECK(av_font_init(&m, h));
        int advance = 5 * h / 6 + 2;
        CHECK(m.height == h && m.width == 4 * h / 6 && m.advance == advance);
        for (int n = 0; n <= 255; ++n) {
            int width = n ? (n - 1) * advance + 4 * h / 6 : 0;
            CHECK(av_font_measure(&m, n, &e) && e.width == width && e.height == (n ? h : 0));
            if (n) CHECK(av_font_cell_x(&m, n - 1) == width - m.width);
            CHECK(av_font_offset(e.width, AV_ANCHOR_START) == 0);
            CHECK(av_font_offset(e.width, AV_ANCHOR_CENTER) == -(width / 2));
            CHECK(av_font_offset(e.width, AV_ANCHOR_END) == -width);
            CHECK(av_font_offset(e.height, AV_ANCHOR_START) == 0);
            CHECK(av_font_offset(e.height, AV_ANCHOR_CENTER) == -(e.height / 2));
            CHECK(av_font_offset(e.height, AV_ANCHOR_END) == -e.height);
        }
    }
}

#ifdef TEST_DISPLAY
static void positions(void)
{
    /* AGONZONE: logical origins around a common raster anchor, not a
     * sequence of rounded advances. Skip directly to arbitrary cells. */
    av_display d;
    av_font_metrics m;
    av_font_extent e;
    CHECK(av_display_init(&d, AV_ASPECT_16_9) && av_font_init(&m, 11));
    CHECK(av_font_measure(&m, 7, &e) && e.width == 73);
    int start = av_font_offset(e.width, AV_ANCHOR_CENTER);
    static const int expected[] = {293, 301, 309, 318, 326, 334, 343};
    for (int i = 6; i >= 0; --i)
        CHECK(av_display_x(&d, 320, start + av_font_cell_x(&m, i)) == expected[i]);
}
#endif

int main(void)
{
    const char *failure = font_cases();
    if (failure) {
        fprintf(stderr, "font: %s\n", failure);
        return 1;
    }
    glyphs();
    spacing();
    dimensions();
#ifdef TEST_DISPLAY
    positions();
#endif
    puts("font: OK");
    return 0;
}
