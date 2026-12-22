/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_SCOREEDIT_CASES_H
#define AGONVEC_TEST_SCOREEDIT_CASES_H

#include <agonvec/scoreedit.h>
#include <string.h>

static const char *scoreedit_cases(void)
{
    av_scoreedit a, b;
    if (!av_scoreedit_init(&a, 0, 120, 0, 0) || a.status != AV_SCOREEDIT_ACTIVE ||
        a.position || memcmp(a.initials, "AAA", 3) || av_scoreedit_remaining(&a, 0) != 1800 ||
        av_scoreedit_init(NULL, 0, 120, 0, 0) || av_scoreedit_init(&a, 5, 0, 0, 0) ||
        av_scoreedit_init(&a, 5, 256, 0, 0)) return "init";
    if (av_scoreedit_update(&a, 1799, 0, '#') || av_scoreedit_remaining(&a, 1799) != 1 ||
        !av_scoreedit_update(&a, 1800, 0, 0) || a.status != AV_SCOREEDIT_TIMEOUT ||
        memcmp(a.initials, "AAA", 3) || av_scoreedit_remaining(&a, 1800) ||
        av_scoreedit_update(&a, 1801, 16, 'Z') || a.status != AV_SCOREEDIT_TIMEOUT ||
        memcmp(a.initials, "AAA", 3)) return "default timeout";

    /* Start with direction, fire and a direct key held. Release separately. */
    if (!av_scoreedit_init(&a, 10, 100, 17, 'X') ||
        av_scoreedit_update(&a, 100, 17, 'X') || av_scoreedit_update(&a, 110, 16, 'X') ||
        a.position || memcmp(a.initials, "AAA", 3) || av_scoreedit_remaining(&a, 110) != 1400 ||
        av_scoreedit_update(&a, 111, 17, 0) || a.initials[0] != 'B' || a.position ||
        av_scoreedit_update(&a, 146, 17, 0) || a.initials[0] != 'B' ||
        av_scoreedit_remaining(&a, 146) != 1465 ||
        av_scoreedit_update(&a, 147, 17, 0) || a.initials[0] != 'C' ||
        av_scoreedit_update(&a, 156, 17, 0) || a.initials[0] != 'C' ||
        av_scoreedit_update(&a, 157, 17, 0) || a.initials[0] != 'D' ||
        av_scoreedit_remaining(&a, 157) != 1500) return "gate or repeat";
    if (av_scoreedit_update(&a, 158, 0, 0) ||
        av_scoreedit_update(&a, 159, 16, ' ') || a.position != 1 ||
        av_scoreedit_update(&a, 260, 16, ' ') || a.position != 1 ||
        av_scoreedit_remaining(&a, 260) != 1399 ||
        av_scoreedit_update(&a, 261, 0, 0) || av_scoreedit_update(&a, 262, 16, 0) ||
        a.position != 2 || av_scoreedit_update(&a, 263, 0, 0) ||
        !av_scoreedit_update(&a, 264, 16, 0) || a.status != AV_SCOREEDIT_CONFIRMED ||
        memcmp(a.initials, "DAA", 3) || av_scoreedit_remaining(&a, 264) ||
        av_scoreedit_update(&a, 264, 16, 0) || av_scoreedit_update(&a, 3000, 0, '\r') ||
        a.status != AV_SCOREEDIT_CONFIRMED) return "one button";

    if (!av_scoreedit_init(&a, 0, 120, 0, '\r') || av_scoreedit_update(&a, 1, 0, '\r') ||
        av_scoreedit_update(&a, 2, 0, 'q') || av_scoreedit_update(&a, 3, 0, 'q') ||
        a.position != 1 || av_scoreedit_update(&a, 4, 0, '7') ||
        av_scoreedit_update(&a, 5, 0, '&') || a.position != 2 ||
        memcmp(a.initials, "Q7&", 3) || av_scoreedit_update(&a, 6, 0, '!') ||
        !av_scoreedit_update(&a, 7, 0, '\r') || a.status != AV_SCOREEDIT_CONFIRMED ||
        memcmp(a.initials, "Q7!", 3)) return "direct";

    if (!av_scoreedit_init(&a, AV_TICK_MAX - 20, 120, 0, 0) ||
        !av_scoreedit_init(&b, 0, 255, 0, 0) || av_scoreedit_remaining(&b, 0) != 3825 ||
        av_scoreedit_update(&a, AV_TICK_MAX - 19, 4, 0) || a.position != 2 ||
        av_scoreedit_update(&a, AV_TICK_MAX - 18, 8, 0) || a.position ||
        av_scoreedit_update(&a, AV_TICK_MAX - 17, 2, 0x0a) || a.initials[0] != '&' ||
        av_scoreedit_update(&a, 18, 2, 0x0a) || a.initials[0] != '*' ||
        av_scoreedit_update(&a, 19, 0, 0) || av_scoreedit_update(&b, 2, 0, 'z') ||
        !av_scoreedit_update(&b, 3, 0, '\r') || memcmp(b.initials, "ZAA", 3) ||
        av_scoreedit_update(&a, 1817, 0, 0) || av_scoreedit_remaining(&a, 1817) != 1 ||
        !av_scoreedit_update(&a, 1818, 0, 0) || a.status != AV_SCOREEDIT_TIMEOUT ||
        memcmp(a.initials, "*AA", 3)) return "wrap or independence";
    if (!av_scoreedit_init(&a, AV_TICK_MAX - 899, 120, 0, 0) ||
        av_scoreedit_update(&a, 899, 0, 'b') || av_scoreedit_remaining(&a, 900) != 1799 ||
        av_scoreedit_update(&a, 2698, 0, 'b') ||
        !av_scoreedit_update(&a, 2699, 0, '\r') || a.status != AV_SCOREEDIT_TIMEOUT ||
        memcmp(a.initials, "BAA", 3)) return "partial timeout";
    return NULL;
}

#ifdef TEST_SCOREEDIT_VIEW
#include <agonvec/scoreedit_view.h>

/* Find an expected absolute move, or a full independently prepared line. */
static bool contains(const av_plot_writer *w, const uint8_t *bytes, size_t count)
{
    for (size_t i = 0; i + count <= av_plot_size(w); i += 6)
        if (!memcmp(w->data + i, bytes, count)) return true;
    return false;
}

static bool line_at(const av_plot_writer *w, const av_display *display,
                    int y, unsigned height, const char *text)
{
    static uint8_t data[12 * AV_TEXT_MAX_GLYPH_BYTES];
    av_plot_writer expected;
    av_text_size size;
    av_text_layout layout = {320, y, 0, AV_ANCHOR_CENTER, AV_ANCHOR_START, AV_TEXT_SKIP};
    return av_plot_init(&expected, data, sizeof data) &&
           av_text_prepare(&size, display, height) &&
           av_text_write(&expected, &size, &layout, text, strlen(text)) == AV_TEXT_OK &&
           contains(w, data, av_plot_size(&expected));
}

static const char *scoreedit_view_cases(av_aspect aspect)
{
    static uint8_t data[AV_SCOREEDIT_VIEW_BYTES];
    av_plot_writer w;
    av_display d;
    av_scoreedit edit;
    if (!av_display_init(&d, aspect) || !av_scoreedit_init(&edit, 0, 120, 0, 0) ||
        !av_plot_init(&w, data, sizeof data) || !av_scoreedit_draw(&w, &d, &edit, 42, 0))
        return "draw";
    bool wide = aspect == AV_ASPECT_16_9;
    const uint8_t heading[] = {25, 4, wide ? 165 : 114, 0, 57, 0};
    const uint8_t caret[] = {25, 4, wide ? 16 : 0, 1, 16, 1};
    const uint8_t initial[] = {25, 4, wide ? 7 : 244, wide ? 1 : 0, 253, 0};
    if (memcmp(data, heading, sizeof heading) || !contains(&w, caret, sizeof caret) ||
        !contains(&w, initial, sizeof initial) || !line_at(&w, &d, 85, 20, "000042") ||
        !line_at(&w, &d, 425, 12, "SAVE IN 15 S")) return "layout";

    av_plot_reset(&w);
    if (av_scoreedit_update(&edit, 10, 4, 0) ||
        !av_scoreedit_draw(&w, &d, &edit, UINT32_MAX, 1809) ||
        !line_at(&w, &d, 85, 20, "4294967295") ||
        !line_at(&w, &d, 425, 12, "SAVE IN 01 S")) return "score or timer";
    const uint8_t moved[] = {25, 4, wide ? 106 : 120, 1, 16, 1};
    if (contains(&w, caret, sizeof caret) || !contains(&w, moved, sizeof moved))
        return "caret";
    size_t n = av_plot_size(&w);
    if (n + 6 >= sizeof data || !av_plot_init(&w, data, n + 5) ||
        !av_plot_absolute(&w, AV_PLOT_MOVE, -1, 2)) return "prefix";
    data[n + 5] = 0x5a;
    if (av_scoreedit_draw(&w, &d, &edit, UINT32_MAX, 1809) || av_plot_size(&w) != 6 ||
        !w.known || w.x != -1 || w.y != 2 || data[2] != 255 || data[n + 5] != 0x5a)
        return "rollback";
    /* Long glyphs in all variable fields. Exercise the advertised capacity. */
    if (!av_plot_init(&w, data, sizeof data) || !av_scoreedit_init(&edit, 0, 120, 0, 0))
        return "capacity setup";
    for (unsigned i = 0; i < 3; ++i) {
        av_scoreedit_update(&edit, 0, 0, '8');
        av_scoreedit_update(&edit, 0, 0, 0);
    }
    if (!av_scoreedit_draw(&w, &d, &edit, 3888888888UL, 840) ||
        av_plot_size(&w) != 4452 || !line_at(&w, &d, 425, 12, "SAVE IN 08 S"))
        return "capacity";
    return NULL;
}
#endif

#endif
