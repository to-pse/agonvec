/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_FONT_CASES_H
#define AGONVEC_TEST_FONT_CASES_H

#include <agonvec/font.h>

/* Compare events directly with the original top-origin ASCII strokes. */
static bool matches(av_glyph glyph, const char *path)
{
    if (!glyph) return false;
    av_font_point p;
    while (*path) {
        if (*path == ' ') {
            ++path;
            continue;
        }
        av_font_event event = av_font_next(&glyph, &p);
        if (*path == '/') {
            if (event != AV_FONT_LIFT) return false;
            ++path;
        } else {
            bool dot = *path == '.';
            if (event != (dot ? AV_FONT_DOT : AV_FONT_POINT) ||
                p.x != (dot ? 2 : path[0] - '0') || p.y != path[1] - '0') return false;
            path += 2;
        }
    }
    return av_font_next(&glyph, &p) == AV_FONT_END &&
           av_font_next(&glyph, &p) == AV_FONT_END;
}

static const char *font_cases(void)
{
    if (!matches(av_font_lookup('A'), "06 20 46/14 34") ||
        !matches(av_font_lookup('8'), "10 30 41 42 33 13 04 05 16 36 45 44 33/13 02 01 10") ||
        !matches(av_font_lookup('^'), "04 20 44") ||
        !matches(av_font_lookup(';'), ".2/.5/25 16") ||
        !matches(av_font_lookup(' '), "")) return "geometry";
    if (av_font_lookup('a') || av_font_lookup('#') || av_font_lookup('\0') ||
        av_font_lookup((char)255)) return "missing";

    static const struct { uint8_t height, width, advance; } sizes[] = {
        {6, 4, 7}, {11, 7, 11}, {12, 8, 12}, {20, 13, 18}, {24, 16, 22},
        {32, 21, 28}, {48, 32, 42}, {72, 48, 62}
    };
    av_font_metrics m;
    av_font_extent extent;
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        if (!av_font_init(&m, sizes[i].height) || m.height != sizes[i].height ||
            m.width != sizes[i].width || m.advance != sizes[i].advance) return "size";
        if (!av_font_measure(&m, 1, &extent) || extent.width != sizes[i].width ||
            extent.height != sizes[i].height) return "single";
    }
    if (av_font_init(&m, 5) || av_font_init(&m, 73) || av_font_init(&m, 268) ||
        m.height != 72 || m.width != 48 || m.advance != 62) return "invalid size";
    if (!av_font_measure(&m, 0, &extent) || extent.width || extent.height) return "empty";
    if (!av_font_measure(&m, 255, &extent) || extent.width != 15796 ||
        extent.height != 72 || av_font_cell_x(&m, 254) != 15748) return "maximum";
    if (av_font_measure(&m, 256, &extent) || av_font_measure(&m, SIZE_MAX, &extent) ||
        extent.width != 15796 || extent.height != 72) return "invalid length";

    /* AGONZONE title and the two games' different GAME OVER centers. */
    if (!av_font_measure(&m, sizeof("AGONZONE") - 1, &extent) || extent.width != 482 ||
        av_font_offset(extent.width, AV_ANCHOR_CENTER) != -241) return "title";
    if (!av_font_init(&m, 32) || !av_font_measure(&m, sizeof("GAME OVER") - 1, &extent) ||
        extent.width != 245 || 320 + av_font_offset(extent.width, AV_ANCHOR_CENTER) != 198 ||
        av_display_anchor(0, 640 - extent.width, AV_ANCHOR_CENTER) != 197 ||
        av_font_offset(extent.height, AV_ANCHOR_END) != -32) return "alignment";
    return NULL;
}

#endif
