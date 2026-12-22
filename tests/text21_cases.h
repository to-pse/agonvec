/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_TEXT21_CASES_H
#define AGONVEC_TEST_TEXT21_CASES_H

#include <agonvec/text_fields.h>
#include <string.h>
#ifdef TEST_SCORES_VIEW
#include <agonvec/scores_view.h>
static uint8_t direct[AV_SCORES_VIEW_BYTES];
#else
static uint8_t direct[52 * AV_TEXT_MAX_GLYPH_BYTES];
#endif
static uint8_t other[sizeof direct];

#define CHECK(test, msg) do { if (!(test)) return msg; } while (0)

#ifdef AGONVEC_TEXT_RESIDENT
#include <agonvec/text_resident.h>

/* Capture what the real bank uploads. As in res20, only GP travels to
 * the Fake VDP. Two adjacent banks cross an ID high-byte boundary. */
enum { BASE = 0x54f0, SLOTS = 2 * AV_TEXT_ALL };
static uint8_t programs[SLOTS][AV_TEXT_MAX_GLYPH_BYTES], lengths[SLOTS];
static unsigned cursor, loading, payload, polls, clears, queries, sends, bytes_sent;
static bool bad, exclusive;

static unsigned word(const uint8_t *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static bool capture(const uint8_t *p, size_t n)
{
    ++sends;
    bytes_sent += n;
    if (payload) {
        if (n != payload || n > sizeof programs[0] || n % 6) return false;
        /* Release clears lengths, but the prior checked bytes remain. */
        if (exclusive && memcmp(programs[loading], p, n)) return false;
        memcpy(programs[loading], p, n);
        lengths[loading] = n;
        payload = 0;
        return true;
    }
    if (n == 1) return *p == 30;
    if (n < 6) return false;
    if (*p == 30) {
        unsigned i = word(p + 4) - BASE;
        if (i >= SLOTS || p[3] != 0x9b) return false;
        cursor = lengths[i];
        return true;
    }
    unsigned i = word(p + 3) - BASE;
    if (i >= SLOTS || p[2] != 0xa0) return false;
    if (p[5] == 3 && !lengths[i]) lengths[i] = 1;
    else if (p[5] == 2 && n == 14 && lengths[i] == (exclusive ? 0 : 1) &&
             !memcmp(p, p + 6, 5) && !p[11]) {
        loading = i;
        payload = word(p + 12);
    } else if (p[5] == 2 && n == 6 && lengths[i]) {
        lengths[i] = 0;
        ++clears;
    } else return false;
    return true;
}

static const char *exclusive_glyphs(av_vdp *v)
{
    static const char all[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-!?*/:^&,;";
    static const uint8_t heights[] = {12, 20, 32, 48};
    av_text_field f = {0};
    av_display display = {false};
    av_text_layout l = {10, 20, 0, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_SKIP};
    av_plot_writer a, b;
    unsigned before = polls;
    CHECK(!av_text_resident_init_exclusive(&f, v, BASE, &display, 5, AV_TEXT_ALL) &&
          !av_text_resident_init_exclusive(&f, v, BASE, &display, 73, AV_TEXT_ALL) &&
          !av_text_resident_init_exclusive(&f, v, BASE, &display, 12, 46) &&
          !av_text_resident_init_exclusive(&f, v, 65535, &display, 12, AV_TEXT_ALL) &&
          !av_text_resident_init_exclusive(&f, v, BASE, NULL, 12, AV_TEXT_ALL) &&
          !sends && polls == before && f.bank.status == AV_RESIDENT_EMPTY, "exclusive validation");
    av_plot_init(&a, direct, sizeof direct);
    CHECK(av_resident_init_exclusive(&f.bank, v, BASE, AV_TEXT_ALL) &&
          av_text_field_write(&a, &f, &l, all, 1) == AV_TEXT_RANGE &&
          !av_text_field_init(&f, &display, 12) && !av_plot_size(&a) &&
          av_resident_release(&f.bank) && !sends, "field not ready");
    unsigned total = 0;
    for (unsigned i = 0; i < sizeof heights; ++i) {
        unsigned h = heights[i];
        uint8_t expected[AV_TEXT_ALL];
        av_plot_reset(&a);
        av_plot_init(&b, other, sizeof other);
        CHECK(av_text_resident_init(&f, v, BASE, &display, h, AV_TEXT_ALL) &&
              av_text_field_write(&a, &f, &l, all, sizeof all - 1) == AV_TEXT_OK, "checked glyphs");
        memcpy(expected, lengths, sizeof expected);
        CHECK(av_resident_release(&f.bank), "checked release");
        exclusive = true;
        sends = bytes_sent = queries = 0;
        before = polls;
        CHECK(av_text_resident_init_exclusive(&f, v, BASE, &display, h, AV_TEXT_ALL) &&
              f.bank.status == AV_RESIDENT_READY && f.bank.owned == AV_TEXT_ALL &&
              !memcmp(expected, lengths, sizeof expected) && !bad, "exclusive geometry");
        CHECK(av_text_field_write(&b, &f, &l, all, sizeof all - 1) == AV_TEXT_OK &&
              av_plot_size(&a) == 47 * 12 && av_plot_size(&b) == av_plot_size(&a) &&
              !memcmp(direct, other, av_plot_size(&a)), "exclusive text");
        /* capture counts everything except GP and cursor requests. */
        unsigned data = 0;
        for (unsigned j = 0; j < AV_TEXT_ALL; ++j) data += lengths[j];
        CHECK(data == (h < 32 ? 1722u : 1782u) && !queries && polls == before + 1 && sends == 94 &&
              bytes_sent == data + 47 * 14, "exclusive packets");
        total += data;
        sends = bytes_sent = 0;
        CHECK(av_resident_release(&f.bank) && !queries && polls == before + 2 &&
              sends == 47 && bytes_sent == 47 * 6 && !bad, "exclusive teardown");
        exclusive = false;
    }
    CHECK(total == 7008, "glyph bytes");
    return NULL;
}

/* Compare normalized absolute endpoints, including lifts, pixel and
 * rectangle modes. The extra MOVE before each CALL is not ink. */
static bool equivalent(const av_plot_writer *a, const av_plot_writer *b)
{
    const uint8_t *q = a->data;
    if (av_plot_size(b) % 12 || b->known) return false;
    int x = 0, y = 0;
    for (const uint8_t *p = b->data; p < b->next; p += 12) {
        if (p[0] != 25 || p[1] != 4 || p[6] != 23 || p[7] || p[8] != 0xa0 || p[11] != 1)
            return false;
        unsigned id = word(p + 9) - BASE;
        if (id >= SLOTS || !lengths[id] || lengths[id] % 6) return false;
        x = (int16_t)word(p + 2);
        y = (int16_t)word(p + 4);
        for (const uint8_t *g = programs[id]; g < programs[id] + lengths[id]; g += 6) {
            if (q == a->next || *g != 25 || *q != 25 || (g[1] & 4)) return false;
            x += (int16_t)word(g + 2);
            y += (int16_t)word(g + 4);
            if (g[1] == AV_PLOT_DOT_FILL) {
                if (memcmp(q, g, 6)) return false;
            } else if (q[1] != g[1] + 4 || (int16_t)word(q + 2) != x ||
                       (int16_t)word(q + 4) != y) return false;
            q += 6;
        }
    }
    return q == a->next && a->known && x == a->x && y == a->y;
}

/* A height-12 CORE bank. Only visible cells consume range and capacity. */
static const char *writer_edges(const av_text_field *f)
{
    av_text_layout l = {0, INT16_MAX, 0, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_SKIP_EXTRA};
    av_plot_writer w;
    av_plot_init(&w, other, 6 + 23);
    other[29] = 0x5a;
    CHECK(av_plot_absolute(&w, AV_PLOT_MOVE, -5, 6) &&
          av_text_field_write(&w, f, &l, " ,;#", 4) == AV_TEXT_OK &&
          av_text_field_write(&w, f, &l, " A", 2) == AV_TEXT_RANGE &&
          av_plot_size(&w) == 6 && w.known && w.x == -5 && w.y == 6, "skipped row");

    l.y = INT16_MAX - 12;
    l.policy = AV_TEXT_QUESTION;
    CHECK(av_text_field_write(&w, f, &l, "12;", 3) == AV_TEXT_FULL &&
          av_text_field_write(&w, f, &l, "1;", 2) == AV_TEXT_RANGE &&
          av_plot_size(&w) == 6 && w.known && w.x == -5 && w.y == 6 &&
          other[29] == 0x5a, "first error and rollback");

    l.dx = INT16_MAX;
    l.x = -100;
    CHECK(av_text_field_write(&w, f, &l, "12", 2) == AV_TEXT_RANGE &&
          av_plot_size(&w) == 6 && w.known &&
          av_text_field_write(&w, f, &l, "1 ", 2) == AV_TEXT_OK &&
          av_plot_size(&w) == 18 && !w.known, "last logical origin");

    av_plot_init(&w, other, 12);
    l.x = INT16_MAX - f->size.x[AV_FONT_GRID_WIDTH];
    l.dx = 0;
    CHECK(av_text_field_write(&w, f, &l, "12", 2) == AV_TEXT_RANGE && !av_plot_size(&w) &&
          av_text_field_write(&w, f, &l, "1 ", 2) == AV_TEXT_OK &&
          av_plot_size(&w) == 12 && word(other + 2) == (unsigned)l.x, "last raster endpoint");
    av_plot_reset(&w);
    l.x = INT16_MIN;
    l.dx = -12;
    CHECK(av_text_field_write(&w, f, &l, " 1", 2) == AV_TEXT_OK &&
          word(other + 2) == (uint16_t)INT16_MIN, "skipped left cell");

    av_plot_init(&w, other, 12 * AV_FONT_MAX_LENGTH);
    memset(direct, '0', AV_FONT_MAX_LENGTH);
    l.x = l.dx = 0;
    CHECK(av_text_field_write(&w, f, &l, (const char *)direct, AV_FONT_MAX_LENGTH) == AV_TEXT_OK &&
          w.next == w.end && word(w.next - 10) ==
          (unsigned)av_display_x(&f->size.display, 0, 254 * 12), "full length");
    return NULL;
}

static const char *glyphs(av_vdp *v, const av_display *display)
{
    static const char sample[] = "0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ.-!?*/:^&,;\0#";
    av_text_field f = {0};
    av_plot_writer a, b;
    av_text_layout l = {100, 40, -7, AV_ANCHOR_START, AV_ANCHOR_START, AV_TEXT_SKIP};
#ifdef __ez80__
    static const uint8_t heights[] = {6, 13, 31, 32, 72};
    for (unsigned i = 0; i < sizeof heights; ++i) {
        unsigned h = heights[i];
#else
    for (unsigned h = 6; h <= 72; ++h) {
#endif
        unsigned before = polls;
        CHECK(av_text_resident_init(&f, v, BASE, display, h, AV_TEXT_ALL), "upload");
        for (int j = 0; j < 3; ++j) {
            l.horizontal = j;
            l.vertical = 2 - j;
            l.policy = j;
            av_plot_init(&a, direct, sizeof direct);
            av_plot_init(&b, other, sizeof other);
            CHECK(av_text_write(&a, &f.size, &l, sample, sizeof sample - 1) == AV_TEXT_OK &&
                  av_text_field_write(&b, &f, &l, sample, sizeof sample - 1) == AV_TEXT_OK &&
                  equivalent(&a, &b), "geometry");
        }
        CHECK(polls == before + 1 && av_resident_release(&f.bank) &&
              polls == before + 2 && !bad, "batch");
    }
    CHECK(av_text_resident_init(&f, v, BASE, display, 12, AV_TEXT_CORE), "core");
    const char *error = writer_edges(&f);
    if (error) return error;
    av_plot_init(&b, other, 30);
    CHECK(av_plot_absolute(&b, AV_PLOT_MOVE, -1, 2) &&
          av_text_field_write(&b, &f, &l, ",; #", 4) == AV_TEXT_OK &&
          av_plot_size(&b) == 6 && b.known, "skip extra");
    l.policy = AV_TEXT_QUESTION;
    CHECK(av_text_field_write(&b, &f, &l, "A;", 2) == AV_TEXT_RANGE &&
          av_text_field_write(&b, &f, &l, "123", 3) == AV_TEXT_FULL &&
          av_plot_size(&b) == 6 && b.known && b.x == -1 && b.y == 2, "rollback");
    CHECK(av_text_field_write(&b, &f, &l, "?!", 2) == AV_TEXT_OK &&
          av_plot_size(&b) == 30 && !b.known && av_resident_release(&f.bank), "exact");
    av_plot_reset(&b);
    CHECK(av_text_field_write(&b, &f, &l, "A", 1) == AV_TEXT_RANGE, "released");
    lengths[3] = 9;
    unsigned before = clears;
    CHECK(!av_text_resident_init(&f, v, BASE, display, 12, AV_TEXT_DIGITS) &&
          f.bank.owned == 3 && av_resident_release(&f.bank) && lengths[3] == 9 &&
          clears == before + 3 && !bad, "partial");
    lengths[3] = 0;
    return NULL;
}
#endif

static const char *text21_cases(void)
{
    av_plot_writer a, b;
    av_text_field field = {0};
#ifdef AGONVEC_TEXT_RESIDENT
    av_vdp v;
    av_vdp_init(&v);
    const char *failure = exclusive_glyphs(&v);
    if (failure) return failure;
#endif
    for (unsigned wide = 0; wide <= 1; ++wide) {
        av_display display = {wide};
        av_text_layout l = {500, 60, 3, AV_ANCHOR_END, AV_ANCHOR_CENTER, AV_TEXT_SKIP};
#ifdef AGONVEC_TEXT_RESIDENT
        const char *error = glyphs(&v, &display);
        if (error) return error;
        CHECK(av_text_resident_init(&field, &v, BASE, &display, 12, AV_TEXT_DIGITS) &&
              !av_text_field_init(&field, &display, 12), "digits");
#else
        CHECK(av_text_field_init(&field, &display, 12), "field");
#endif
        static const struct { uint32_t value; uint8_t pad; const char *expected; } cases[] = {
            {0, 0, "0"}, {9, 2, "09"}, {123, 6, "000123"}, {124, 6, "000124"},
            {1000000, 6, "1000000"}, {0x80000000UL, 0, "2147483648"},
            {UINT32_MAX, 6, "4294967295"}
        };
        for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
            av_plot_init(&a, direct, sizeof direct);
            av_plot_init(&b, other, sizeof other);
            const char *s = cases[i].expected;
            CHECK(av_text_write(&a, &field.size, &l, s, strlen(s)) == AV_TEXT_OK &&
                  av_text_field_number(&b, &field, &l, cases[i].value, cases[i].pad) == AV_TEXT_OK,
                  "format");
#ifdef AGONVEC_TEXT_RESIDENT
            CHECK(equivalent(&a, &b) && av_plot_size(&b) == 12 * strlen(s), "number");
#else
            CHECK(av_plot_size(&a) == av_plot_size(&b) && !memcmp(direct, other, av_plot_size(&a)),
                  "number");
#endif
        }
        l.x = INT16_MAX;
        l.horizontal = AV_ANCHOR_START;
        CHECK(av_text_field_number(&b, &field, &l, 1, 11) == AV_TEXT_RANGE &&
              av_text_field_number(&b, &field, &l, 1, 1) == AV_TEXT_RANGE &&
              av_text_field_write(&b, &field, &l, NULL, 256) == AV_TEXT_RANGE, "range");
#ifdef AGONVEC_TEXT_RESIDENT
        CHECK(av_resident_release(&field.bank), "digits release");
#endif
#ifdef TEST_SCORES_VIEW
        av_text_field title = {0}, body = {0};
        av_score_entry rows[10];
        av_scores scores;
        CHECK(av_scores_init(&scores, rows, 10) && av_text_field_init(&body, &display, 12) &&
              av_text_field_init(&title, &display, 32), "table setup");
#ifdef AGONVEC_TEXT_RESIDENT
        av_text_field large = {0};
        CHECK(av_text_resident_init(&field, &v, BASE, &display, 12, AV_TEXT_CORE) &&
              av_text_resident_init(&large, &v, BASE + AV_TEXT_ALL, &display, 32, AV_TEXT_CORE),
              "table banks");
#endif
        for (unsigned n = 0; n <= 10; ++n) {
            if (n) CHECK(av_scores_insert(&scores, UINT32_MAX - n + 1, "A&!") == (int)n - 1,
                         "insert");
            if (n != 0 && n != 3 && n != 10) continue;
            av_plot_init(&a, direct, sizeof direct);
            CHECK(av_scores_draw(&a, &scores, &title, &body) && a.y >= 398 && a.y <= 410,
                  "table");
            size_t bytes = av_plot_size(&a);
            av_plot_init(&a, direct, bytes - 1);
            CHECK(!av_scores_draw(&a, &scores, &title, &body) && !av_plot_size(&a), "short");
            av_plot_init(&a, direct, bytes);
            CHECK(av_scores_draw(&a, &scores, &title, &body), "exact table");
#ifdef AGONVEC_TEXT_RESIDENT
            size_t needed = (124 + 4 * n) * 12;
            av_plot_init(&b, other, needed - 1);
            CHECK(!av_scores_draw(&b, &scores, &large, &field) && !av_plot_size(&b), "short calls");
            av_plot_init(&b, other, needed);
            CHECK(av_scores_draw(&b, &scores, &large, &field) && av_plot_size(&b) == needed &&
                  equivalent(&a, &b), "table calls");
            /* First row's last digit (or dash), right-aligned at logical +178. */
            unsigned last = n ? 36 : 32;
            CHECK(word(other + last * 12 + 2) == (unsigned)av_display_x(&display, 320, 170) &&
                  word(other + last * 12 + 4) == 110 &&
                  word(other + last * 12 + 9) == BASE + (n ? 5 : 37), "score column");
#endif
        }
#ifdef AGONVEC_TEXT_RESIDENT
        CHECK(av_resident_release(&large.bank) && av_resident_release(&field.bank), "release");
#endif
#endif
#ifdef AGONVEC_TEXT_RESIDENT
        for (unsigned i = 0; i < SLOTS; ++i) CHECK(!lengths[i] && !bad, "leak");
#endif
    }
    return NULL;
}
#undef CHECK
#endif
