/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_TEXT_CASES_H
#define AGONVEC_TEST_TEXT_CASES_H

#include <agonvec/text.h>
#ifdef AGONVEC_TEXT_RELATIVE
#include <agonvec/text_relative.h>
#endif
#include <string.h>

/* Fixed PLOT bytes and final pen, checked on host and target. */
static const char *text_cases(void)
{
#define REQUIRE(expr, label) do { if (!(expr)) return label; } while (0)
#define PEN(px, py) (w.known && w.x == (px) && w.y == (py))
#define LIST(a) (av_plot_size(&w) == sizeof(a) && !memcmp(data, a, sizeof(a)))
    av_text_size small, large;
    av_display d;
    av_plot_writer w;
    uint8_t data[44];
    REQUIRE(av_display_init(&d, AV_ASPECT_4_3) && av_text_prepare(&small, &d, 12) &&
            av_text_prepare(&large, &d, 32), "setup");
    static const uint8_t dash[] = {25, 4, 2, 0, 6, 0, 25, 5, 6, 0, 6, 0};
    av_glyph g = av_font_lookup('-');
    REQUIRE(av_plot_init(&w, data, sizeof dash) &&
            av_text_glyph(&w, &small, g, 0, 0) == AV_TEXT_OK &&
            LIST(dash) && PEN(6, 6), "dash");
    av_plot_reuse(&w);
    REQUIRE(av_text_glyph(&w, &small, g, 4, 0) == AV_TEXT_OK &&
            av_plot_size(&w) == 6 && data[1] == 5 && PEN(10, 6), "continue");
    static const uint8_t bang[] = {
        25, 4, 2, 0, 7, 0, 25, 5, 2, 0, 15, 0, 25, 0x45, 2, 0, 19, 0
    };
    REQUIRE(av_plot_init(&w, data, sizeof bang) &&
            av_text_glyph(&w, &small, av_font_lookup('!'), -2, 7) == AV_TEXT_OK &&
            LIST(bang) && PEN(2, 19), "pixel");

    /* A 4:3 fill ends one pixel right of the comma's next stroke. */
    static const uint8_t comma[] = {
        25, 4, 19, 0, 26, 0, 25, 0x61, 2, 0, 2, 0,
        25, 4, 20, 0, 28, 0, 25, 5, 15, 0, 34, 0
    };
    REQUIRE(av_plot_init(&w, data, sizeof comma) &&
            av_text_glyph(&w, &large, av_font_lookup(','), 10, 2) == AV_TEXT_OK &&
            LIST(comma) && PEN(15, 34), "comma");

    /* Width 49, origin offsets -23 and +5. Round separately from local X. */
    av_text_layout layout = {100, 80, 1, AV_ANCHOR_CENTER, AV_ANCHOR_END, AV_TEXT_SKIP};
    static const uint8_t caption[] = {
        25, 4, 83, 0, 80, 0, 25, 5, 91, 0, 48, 0, 25, 5, 99, 0, 80, 0,
        25, 4, 87, 0, 69, 0, 25, 5, 95, 0, 69, 0,
        25, 4, 111, 0, 78, 0, 25, 0x61, 1, 0, 2, 0
    };
    REQUIRE(av_display_init(&d, AV_ASPECT_16_9) && av_text_prepare(&large, &d, 32), "wide");
    data[41] = 0x5a;
    REQUIRE(av_plot_init(&w, data, 41) && av_plot_absolute(&w, AV_PLOT_MOVE, -1, 2) &&
            av_text_write(&w, &large, &layout, "A.", 2) == AV_TEXT_FULL &&
            av_plot_size(&w) == 6 && PEN(-1, 2) && data[41] == 0x5a, "rollback");
    av_plot_reset(&w);
    REQUIRE(av_text_write(&w, &large, &layout, "A.", 2) == AV_TEXT_FULL &&
            !av_plot_size(&w) && !w.known && data[41] == 0x5a, "short fill");
    REQUIRE(av_plot_init(&w, data, sizeof caption) &&
            av_text_write(&w, &large, &layout, "A.", 2) == AV_TEXT_OK &&
            LIST(caption) && PEN(112, 80), "caption");
    REQUIRE(av_text_write(&w, &large, &layout, " #", 2) == AV_TEXT_OK &&
            LIST(caption) && PEN(112, 80), "blank");
    av_plot_reset(&w);
    REQUIRE(av_text_glyph(&w, &small, av_font_lookup('V'), 32759, 32755) == AV_TEXT_OK &&
            PEN(32767, 32755) && av_text_glyph(&w, &small, g, 32760, 0) == AV_TEXT_RANGE &&
            av_plot_size(&w) == 18 && PEN(32767, 32755), "range");
    layout.dx = INT16_MIN;
    REQUIRE(av_text_write(&w, &large, &layout, "A", 1) == AV_TEXT_RANGE &&
            PEN(32767, 32755), "offset");
#ifdef AGONVEC_TEXT_RELATIVE
    static const uint8_t letter[] = {
        25, 4, 10, 0, 20, 0, 25, 0, 0, 0, 0, 0,
        25, 1, 0, 0, 12, 0, 25, 1, 8, 0, 0, 0
    };
    layout = (av_text_layout){10, 20, 0, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_SKIP_EXTRA};
    REQUIRE(av_plot_init(&w, data, sizeof letter) &&
            av_plot_absolute(&w, AV_PLOT_MOVE, 10, 20) &&
            av_text_glyph_relative(&w, &small, av_font_lookup('L')) == AV_TEXT_OK &&
            LIST(letter) && PEN(18, 32), "relative zero move");
    av_plot_reset(&w);
    REQUIRE(av_text_write_relative(&w, &small, &layout, "L ,;", 4) == AV_TEXT_OK &&
            LIST(letter) && PEN(18, 32), "relative cell");
    static const uint8_t dots[] = {
        25, 0, 7, 0, 8, 0, 25, 0x61, 1, 0, 2, 0,
        25, 0, 255, 255, 14, 0, 25, 0x61, 1, 0, 2, 0
    };
    av_plot_reset(&w);
    REQUIRE(av_text_glyph_relative(&w, &large, av_font_lookup(':')) == AV_TEXT_OK &&
            LIST(dots) && !w.known, "relative dots");
    uint8_t title[343];
    layout.x = 320;
    layout.y = 32;
    layout.horizontal = AV_ANCHOR_CENTER;
    title[341] = 0x5a;
    REQUIRE(av_text_prepare(&large, &d, 72) && av_plot_init(&w, title, 341) &&
            av_text_write_relative(&w, &large, &layout, "AGONZONE", 8) == AV_TEXT_FULL &&
            !av_plot_size(&w) && !w.known && title[341] == 0x5a, "relative rollback");
    REQUIRE(av_plot_init(&w, title, 342) &&
            av_text_write_relative(&w, &large, &layout, "AGONZONE", 8) == AV_TEXT_OK &&
            w.next == w.end && PEN(492, 68), "relative title");
#endif
#undef LIST
#undef PEN
#undef REQUIRE
    return NULL;
}

#endif
