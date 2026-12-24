/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Reference geometry from AGONOIDS src/vectorfont.c and AGONZONE
 * src/vector_hud.inc. */
#include "../text_cases.h"
#include "font_paths.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

typedef struct {
    const uint8_t *next, *end;
    int x, y;
    bool known;
} trace;

static int component(const uint8_t *p)
{
    int n = p[0] + 256 * p[1];
    return n >= 32768 ? n - 65536 : n;
}

/* Normalize emitted PLOT commands to ordered raster endpoints. The games'
 * initial MOVE to each cell is folded into its first operation. */
static void expect(trace *t, int op, int x, int y)
{
    if (!op && t->known && t->x == x && t->y == y) return;
    const uint8_t *p = t->next;
    CHECK(t->end - p >= 6 && p[0] == 25 && (p[1] & ~4) == op);
    int u = component(p + 2), v = component(p + 4);
    if (!(p[1] & 4)) {
        CHECK(t->known);
        u += t->x;
        v += t->y;
    }
    CHECK(u == x && v == y);
    t->x = x;
    t->y = y;
    t->known = true;
    t->next += 6;
}

static int aspect(int v, bool wide)
{
    return wide ? (3 * v + (v < 0 ? -2 : 2)) / 4 : v;
}

/* Follow the original ASCII path, including the bottom-right endpoint
 * of a filled dot. Every DRAW therefore checks both ends of its segment. */
static void reference(trace *t, const char *path, int h, bool wide, int x, int y)
{
    bool down = false;
    while (*path) {
        if (*path == ' ' || *path == '/') {
            if (*path++ == '/') down = false;
            continue;
        }
        bool dot = *path == '.';
        int nx = x + aspect((dot ? 2 : path[0] - '0') * h / 6, wide);
        int ny = y + (path[1] - '0') * h / 6;
        if (dot && h >= 32) {
            expect(t, 0, nx - 1, ny - 2);
            expect(t, 0x61, nx + !wide, ny);
        } else {
            expect(t, dot ? 0x41 : down, nx, ny);
        }
        down = true;
        path += 2;
    }
}

static void finish(const trace *t, const av_plot_writer *w)
{
    CHECK(t->next == t->end && t->known == w->known);
    if (t->known) CHECK(t->x == w->x && t->y == w->y);
}

static void glyphs(void)
{
    uint8_t data[AV_TEXT_MAX_GLYPH_BYTES];
    av_plot_writer w;
    CHECK(av_plot_init(&w, data, sizeof data));
    for (int wide = 0; wide <= 1; ++wide) {
        av_display d;
        av_text_size s;
        CHECK(av_display_init(&d, wide ? AV_ASPECT_16_9 : AV_ASPECT_4_3));
        for (int h = 6; h <= 72; ++h) {
            CHECK(av_text_prepare(&s, &d, h));
            for (int i = 0; i <= 6; ++i) CHECK(s.y[i] == i * h / 6);
            for (int i = 0; i <= 4; ++i) CHECK(s.x[i] == aspect(i * h / 6, wide));
            size_t maximum = 0;
            for (int c = 0; c < 256; ++c) {
                if (!paths[c]) continue;
                av_plot_reset(&w);
                CHECK(av_text_glyph(&w, &s, av_font_lookup(c), -71, 490) == AV_TEXT_OK);
                trace t = {.next = data, .end = data + av_plot_size(&w)};
                reference(&t, paths[c], h, wide, -71, 490);
                finish(&t, &w);
                if (av_plot_size(&w) > maximum) maximum = av_plot_size(&w);
            }
            CHECK(maximum == sizeof data);
        }
        av_text_size before = s;
        CHECK(!av_text_prepare(&s, &d, 5) && !av_text_prepare(&s, &d, 73) &&
              !av_text_prepare(&s, &d, 268) && !memcmp(&s, &before, sizeof s));
    }
}

static int aligned(int n, av_anchor a)
{
    return a == AV_ANCHOR_START ? 0 : a == AV_ANCHOR_CENTER ? n / 2 : n;
}

static void line(const av_text_size *s, av_text_layout layout, const char *text, int n)
{
    uint8_t data[4096];
    av_plot_writer w;
    CHECK(av_plot_init(&w, data, sizeof data));
    CHECK(av_text_write(&w, s, &layout, text, n) == AV_TEXT_OK);
    trace t = {.next = data, .end = data + av_plot_size(&w)};
    int h = s->metrics.height, step = h * 5 / 6 + 2;
    int width = n ? (n - 1) * step + h * 4 / 6 : 0;
    int dx = layout.dx - aligned(width, layout.horizontal);
    int y = layout.y - aligned(h, layout.vertical);
    for (int i = 0; i < n; ++i) {
        unsigned char c = text[i];
        if (layout.policy == AV_TEXT_SKIP_EXTRA && (c == ',' || c == ';')) continue;
        if (!paths[c] && layout.policy == AV_TEXT_QUESTION) c = '?';
        if (paths[c]) reference(&t, paths[c], h, s->display.wide,
                                layout.x + aspect(dx + i * step, s->display.wide), y);
    }
    finish(&t, &w);
}

static void lines(void)
{
    static const int heights[] = {11, 12, 20, 24, 32, 48, 72};
    static const char sample[] = " A#.,;\0Q8! ";
    for (int wide = 0; wide <= 1; ++wide) {
        av_display d;
        av_text_size s;
        CHECK(av_display_init(&d, wide ? AV_ASPECT_16_9 : AV_ASPECT_4_3));
        for (size_t j = 0; j < sizeof heights / sizeof heights[0]; ++j) {
            CHECK(av_text_prepare(&s, &d, heights[j]));
            for (int x = AV_ANCHOR_START; x <= AV_ANCHOR_END; ++x)
                for (int y = AV_ANCHOR_START; y <= AV_ANCHOR_END; ++y)
                    for (int policy = AV_TEXT_SKIP; policy <= AV_TEXT_SKIP_EXTRA; ++policy)
                        for (int phase = -4; phase <= 4; ++phase) {
                            av_text_layout a = {320, 240, phase, x, y, policy};
                            line(&s, a, sample, sizeof sample - 1);
                        }
        }
        CHECK(av_text_prepare(&s, &d, 32));
        av_text_layout a = {320, 164, 0, AV_ANCHOR_CENTER, AV_ANCHOR_START, AV_TEXT_SKIP};
        line(&s, a, "GAME OVER", 9);
        a.dx = -123;  /* AGONOIDS free-space centering: 197 rather than 198 */
        a.horizontal = AV_ANCHOR_START;
        line(&s, a, "GAME OVER", 9);
        line(&s, a, NULL, 0);
        char long_text[255];
        memset(long_text, '-', sizeof long_text);
        line(&s, a, long_text, 255);
    }
}

/* Sweep every capacity, with and without a committed prefix. Test failure
 * on the final fill, in a later glyph and in the longest path. */
static void capacities(const av_text_size *s, const char *str, bool single)
{
    uint8_t expected[256], buf[266];
    av_plot_writer w;
    av_text_layout a = {20, 10, 0, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_SKIP};
    size_t n = strlen(str);
    CHECK(av_plot_init(&w, expected, sizeof expected));
    CHECK(av_text_write(&w, s, &a, str, n) == AV_TEXT_OK);
    size_t need = av_plot_size(&w);
    int x = w.x, y = w.y;
    for (size_t prefix = 0; prefix <= 6; prefix += 6) {
        for (size_t cap = 0; cap <= need; ++cap) {
            memset(buf, 0xa5, sizeof buf);
            CHECK(av_plot_init(&w, buf + 2, prefix + cap));
            if (prefix) CHECK(av_plot_absolute(&w, AV_PLOT_MOVE, 1, 2));
            av_text_result result = single ? av_text_glyph(&w, s, av_font_lookup(*str), 20, 10)
                                           : av_text_write(&w, s, &a, str, n);
            CHECK(result == (cap < need ? AV_TEXT_FULL : AV_TEXT_OK));
            CHECK(av_plot_size(&w) == prefix + (cap == need ? need : 0));
            if (prefix) CHECK(!memcmp(buf + 2, (uint8_t[]){25, 4, 1, 0, 2, 0}, 6));
            if (cap == need) {
                CHECK(!memcmp(buf + 2 + prefix, expected, need));
                CHECK(w.known && w.x == x && w.y == y);
            } else {
                CHECK(w.known == !!prefix && (!prefix || (w.x == 1 && w.y == 2)));
                if (cap >= 6) CHECK(av_plot_absolute(&w, AV_PLOT_MOVE, 7, 8) &&
                                    w.x == 7 && w.y == 8 && av_plot_size(&w) == prefix + 6);
            }
            for (size_t i = 0; i < sizeof buf; ++i)
                if (i < 2 || i >= 2 + prefix + cap) CHECK(buf[i] == 0xa5);
        }
    }
}

static void limits(void)
{
    av_display d;
    av_text_size s, other;
    av_plot_writer w, second;
    uint8_t data[64], more[64];
    CHECK(av_display_init(&d, AV_ASPECT_4_3) && av_text_prepare(&s, &d, 72));
    CHECK(av_display_init(&d, AV_ASPECT_16_9) && av_text_prepare(&other, &d, 11));
    CHECK(av_plot_init(&w, data, sizeof data) && av_plot_init(&second, more, sizeof more));
    CHECK(av_text_glyph(&w, &s, av_font_lookup('L'), INT16_MIN, INT16_MIN) == AV_TEXT_OK);
    CHECK(av_text_glyph(&second, &other, av_font_lookup('L'), 0, 0) == AV_TEXT_OK);
    CHECK(w.x == -32720 && w.y == -32696 && second.x == 5 && second.y == 11);
    CHECK(av_text_glyph(&w, &s, NULL, 0, 0) == AV_TEXT_OK);
    CHECK(av_text_glyph(&w, &s, av_font_lookup('L'), 0, 32696) == AV_TEXT_RANGE);
    av_text_layout a = {32719, 32695, 0, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_SKIP};
    CHECK(av_text_write(&w, &s, &a, "LL", 2) == AV_TEXT_RANGE);
    CHECK(av_text_write(&w, &s, &a, "", 256) == AV_TEXT_RANGE);
    CHECK(av_text_write(&w, &s, &a, "", SIZE_MAX) == AV_TEXT_RANGE);
    CHECK(av_plot_size(&w) == 18 && w.known && w.x == -32720 && w.y == -32696);
    CHECK(av_text_write(&w, &s, &a, "L", 1) == AV_TEXT_OK && w.x == 32767 && w.y == 32767);
    a.x = INT16_MIN;
    a.dx = -1;
    CHECK(av_text_write(&w, &s, &a, ".", 1) == AV_TEXT_RANGE);
    a.dx = INT16_MAX;
    CHECK(av_text_write(&w, &s, &a, " .", 2) == AV_TEXT_RANGE);
    a.dx = 0;
    a.y = INT16_MIN;
    a.vertical = AV_ANCHOR_END;
    CHECK(av_text_write(&w, &s, &a, "L", 1) == AV_TEXT_RANGE);
    CHECK(w.x == 32767 && w.y == 32767 && av_plot_size(&w) == 36);
    CHECK(second.x == 5 && second.y == 11 && av_plot_size(&second) == 18);

    capacities(&s, "8", true);
    capacities(&s, ";", true);
    capacities(&s, "8A;", false);
    capacities(&other, "!", true);
    CHECK(av_text_prepare(&other, &d, 32));
    capacities(&other, ",", true);
    capacities(&other, "A.", false);
}

#ifdef AGONVEC_TEXT_RELATIVE
void relative_cases(void);
#endif

int main(void)
{
    const char *failure = text_cases();
    if (failure) {
        fprintf(stderr, "text: %s\n", failure);
        return 1;
    }
    glyphs();
    lines();
    limits();
#ifdef AGONVEC_TEXT_RELATIVE
    relative_cases();
#endif
    puts("text: OK");
    return 0;
}
