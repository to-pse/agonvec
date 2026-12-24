/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Byte oracle for AGONZONE Z13a (d6ffe69b), vector_hud.inc:44-72.
 * The 45 original ASCII paths are already in the shared font fixture. */
#include <agonvec/text_relative.h>
#include "font_paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

typedef struct {
    const uint8_t *p, *end;
    int x, y;
} trace;

/* Compare all six bytes, including absolute/relative mode and sign bytes. */
static void check_plot(trace *t, int mode, int x, int y)
{
    int dx = mode == 4 ? x : x - t->x;
    int dy = mode == 4 ? y : y - t->y;
    uint8_t bytes[] = {25, mode, dx, (uint16_t)dx >> 8, dy, (uint16_t)dy >> 8};
    CHECK(t->end - t->p >= 6 && !memcmp(t->p, bytes, 6));
    t->p += 6;
    t->x = x;
    t->y = y;
}

static int aspect(int v, bool wide)
{
    return wide ? (3 * v + (v < 0 ? -2 : 2)) / 4 : v;
}

static void check_path(trace *t, unsigned char c, int h, bool wide)
{
    int x = t->x, y = t->y;
    bool down = false;
    for (const char *q = paths[c]; *q; ) {
        if (*q == ' ' || *q == '/') {
            if (*q++ == '/') down = false;
            continue;
        }
        bool dot = *q == '.';
        int nx = x + aspect((dot ? 2 : q[0] - '0') * h / 6, wide);
        int ny = y + (q[1] - '0') * h / 6;
        if (dot && h >= 32) {
            check_plot(t, 0, nx - 1, ny - 2);
            check_plot(t, 0x61, nx + !wide, ny);
        } else if (dot || down || (c != ',' && c != ';') || nx != t->x || ny != t->y) {
            check_plot(t, dot ? 0x41 : down, nx, ny);
        }
        down = true;
        q += 2;
    }
}

static void programs(av_display d, int h)
{
    static const char core[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-!?*/:^&";
    av_text_size s;
    av_plot_writer w;
    uint8_t buf[6 + AV_TEXT_MAX_GLYPH_BYTES];
    CHECK(av_text_prepare(&s, &d, h));
    size_t digits = 0;
    for (const char *c = core; *c; ++c) {
        av_glyph g = av_font_lookup(*c);
        CHECK(av_plot_init(&w, buf, sizeof buf) &&
              av_text_glyph_relative(&w, &s, g) == AV_TEXT_OK && !w.known);
        trace t = {buf, w.next, 0, 0};
        check_path(&t, *c, h, d.wide);
        CHECK(t.p == t.end);
        size_t n = av_plot_size(&w);
        if (*c <= '9' && *c >= '0') digits += n;
        CHECK(av_plot_init(&w, buf, 6 + n) && av_plot_absolute(&w, AV_PLOT_MOVE, -13, 57) &&
              av_text_glyph_relative(&w, &s, g) == AV_TEXT_OK && w.next == w.end &&
              w.known && w.x == t.x - 13 && w.y == t.y + 57);
        t = (trace){buf + 6, w.next, -13, 57};
        check_path(&t, *c, h, d.wide);
        CHECK(t.p == t.end);
    }
    CHECK(digits == 504);
}

static void captions(av_display d)
{
    /* Z13a HUD, radar, title, score columns and fixed-slot contents.
     * X is the logical start or centre before correction about anchor. */
    static const struct {
        const char *text;
        int h, anchor, x, y;
        bool centre;
    } rows[] = {
        {"SCORE", 20, 632, 376, 36, false}, {"HIGH SCORE", 12, 632, 376, 66, false},
        {"GAME OVER", 32, 320, 198, 164, false}, {"ENEMY IN RANGE", 11, 8, 8, 12, false},
        {"LEFT", 11, 8, 107, 52, false}, {"AGONZONE", 72, 320, 320, 32, true},
        {"PRESS FIRE TO START", 24, 320, 320, 356, true},
        {"V0.2.0", 12, 628, 546, 456, false}, {"HIGH SCORES", 32, 320, 320, 18, true},
        {"NAME", 12, 320, 270, 65, true}, {"000128", 12, 320, 426, 92, false},
        {"8", 48, 320, 304, 205, false}, {"^", 12, 320, 316, 264, false},
        {"5", 12, 320, 356, 425, false}, {" A,;# B ", 11, 8, 8, 52, false}
    };
    uint8_t buf[2048];
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        const char *str = rows[i].text;
        size_t n = strlen(str);
        int h = rows[i].h, step = h * 5 / 6 + 2;
        av_text_layout l = {rows[i].anchor, rows[i].y, rows[i].x - rows[i].anchor,
                            rows[i].centre ? AV_ANCHOR_CENTER : AV_ANCHOR_START,
                            AV_ANCHOR_START, AV_TEXT_SKIP_EXTRA};
        av_text_size s;
        av_plot_writer w;
        CHECK(av_text_prepare(&s, &d, h) && av_plot_init(&w, buf, sizeof buf));
        int dx = l.dx - (rows[i].centre ? (((int)n - 1) * step + h * 4 / 6) / 2 : 0);
        /* Even a pen already at the first origin must not elide the cell MOVE. */
        CHECK(av_plot_absolute(&w, AV_PLOT_MOVE, l.x + aspect(dx, d.wide), l.y));
        av_plot_reuse(&w);
        CHECK(av_text_write_relative(&w, &s, &l, str, n) == AV_TEXT_OK);
        trace t = {buf, w.next, 0, 0};
        for (size_t j = 0; j < n; ++j, dx += step) {
            unsigned char c = str[j];
            if (!paths[c] || c == ' ' || c == ',' || c == ';') continue;
            check_plot(&t, 4, l.x + aspect(dx, d.wide), l.y);
            check_path(&t, c, h, d.wide);
        }
        CHECK(t.p == t.end && w.known && w.x == t.x && w.y == t.y);
        if (h == 72) {
            CHECK(av_plot_size(&w) == 342);
            av_plot_reset(&w);
            CHECK(av_text_write(&w, &s, &l, str, n) == AV_TEXT_OK && av_plot_size(&w) == 294);
        }
    }
}

static void bounds(av_display d)
{
    av_text_size s;
    av_plot_writer w;
    av_text_layout l = {1, 2, 0, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_QUESTION};
    uint8_t buf[256];
    CHECK(av_text_prepare(&s, &d, 32));
    for (int line = 0; line <= 1; ++line) {
        size_t need = line ? 108 + 18 : 102;
        for (size_t cap = 0; cap <= need; ++cap) {
            memset(buf, 0xa5, sizeof buf);
            CHECK(av_plot_init(&w, buf, 6 + cap) && av_plot_absolute(&w, AV_PLOT_MOVE, 1, 2));
            av_text_result result = line ? av_text_write_relative(&w, &s, &l, "8.", 2)
                                         : av_text_glyph_relative(&w, &s, av_font_lookup('8'));
            CHECK(result == (cap == need ? AV_TEXT_OK : AV_TEXT_FULL));
            CHECK(!memcmp(buf, (uint8_t[]){25, 4, 1, 0, 2, 0}, 6) && buf[6 + cap] == 0xa5);
            CHECK(w.known && (cap == need ? w.next == w.end :
                  (w.next == buf + 6 && w.x == 1 && w.y == 2)));
        }
    }
    CHECK(av_plot_init(&w, buf, sizeof buf));
    CHECK(av_text_write_relative(&w, &s, &l, "#,;", 3) == AV_TEXT_OK);
    /* The additional glyphs keep the resident encoding: a coincident
     * MOVE after a dot is elided, never the first MOVE of a program. */
    CHECK(av_plot_size(&w) == (d.wide ? 9 + 4 + 6 : 9 + 5 + 7) * 6u);
    trace t = {buf, w.next, 0, 0};
    check_plot(&t, 4, 1, 2);
    check_path(&t, '?', 32, d.wide);
    check_plot(&t, 4, 1 + aspect(28, d.wide), 2);
    check_path(&t, ',', 32, d.wide);
    check_plot(&t, 4, 1 + aspect(56, d.wide), 2);
    check_path(&t, ';', 32, d.wide);
    CHECK(t.p == t.end && w.known && w.x == t.x && w.y == t.y);
    av_plot_reset(&w);
    CHECK(av_plot_absolute(&w, AV_PLOT_MOVE, INT16_MAX, 0));
    l.x = INT16_MAX - s.x[4];
    CHECK(av_text_glyph_relative(&w, &s, NULL) == AV_TEXT_OK &&
          av_text_glyph_relative(&w, &s, av_font_lookup(' ')) == AV_TEXT_OK &&
          av_text_glyph_relative(&w, &s, av_font_lookup('L')) == AV_TEXT_RANGE &&
          av_text_write_relative(&w, &s, &l, "LL", 2) == AV_TEXT_RANGE &&
          av_text_write_relative(&w, &s, &l, NULL, 0) == AV_TEXT_OK &&
          av_text_write_relative(&w, &s, &l, "", SIZE_MAX) == AV_TEXT_RANGE);
    l.dx = INT16_MAX;
    l.policy = AV_TEXT_SKIP_EXTRA;
    CHECK(av_text_write_relative(&w, &s, &l, " ,;#", 4) == AV_TEXT_OK &&
          av_text_write_relative(&w, &s, &l, " L", 2) == AV_TEXT_RANGE &&
          av_plot_size(&w) == 6 && w.known && w.x == INT16_MAX && w.y == 0);
    CHECK(av_plot_init(&w, buf, 6) && av_plot_absolute(&w, AV_PLOT_MOVE, INT16_MAX, 0) &&
          av_text_glyph_relative(&w, &s, av_font_lookup('L')) == AV_TEXT_RANGE);
}

void relative_cases(void)
{
    static const uint8_t heights[] = {11, 12, 20, 24, 32, 48, 72};
    for (int wide = 0; wide <= 1; ++wide) {
        av_display d;
        CHECK(av_display_init(&d, wide ? AV_ASPECT_16_9 : AV_ASPECT_4_3));
        for (size_t i = 0; i < sizeof heights; ++i) programs(d, heights[i]);
        captions(d);
        bounds(d);
    }
    puts("text_relative: OK");
}
