/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Shared layout from AGONZONE draw_entry and AGONOIDS menu_render. */
#include <agonvec/scoreedit_view.h>

static bool caption(av_plot_writer *w, const av_text_size *size, int y,
                    const char *text, size_t length)
{
    av_text_layout layout = {320, y, 0, AV_ANCHOR_CENTER, AV_ANCHOR_START, AV_TEXT_SKIP};
    return av_text_write(w, size, &layout, text, length) == AV_TEXT_OK;
}

bool av_scoreedit_draw(av_plot_writer *writer, const av_display *display,
                       const av_scoreedit *edit, uint32_t score, av_tick now)
{
    av_plot_writer out = *writer;
    av_text_size size;
    char digits[10];
    unsigned first = sizeof digits;
    while (first > 4 || score) {
        digits[--first] = '0' + score % 10;
        score /= 10;
    }

#define LINE(y, s) caption(&out, &size, y, s, sizeof(s) - 1)
    av_text_prepare(&size, display, 32);
    if (!LINE(25, "NEW HIGH SCORE!")) return false;
    av_text_prepare(&size, display, 20);
    if (!caption(&out, &size, 85, digits + first, sizeof digits - first) ||
        !LINE(135, "YOUR INITIALS") ||
        !LINE(365, "FIRE: NEXT/SAVE   ENTER: OK")) return false;

    av_text_prepare(&size, display, 12);
    char timer[] = "SAVE IN 00 S";
    unsigned seconds = (av_scoreedit_remaining(edit, now) + edit->rate - 1) / edit->rate;
    timer[8] = '0' + seconds / 10;
    timer[9] = '0' + seconds % 10;
    if (!LINE(320, "TYPE OR USE UP/DOWN   LEFT/RIGHT: MOVE") ||
        !LINE(425, timer)) return false;
#undef LINE

    /* Keep the same logical cell centres (260, 320, 380) for the caret. */
    int dx = edit->position * 60 - 60;
    if (av_text_glyph(&out, &size, av_font_lookup('^'),
                      av_display_x(display, 320, dx - 4), 264) != AV_TEXT_OK) return false;
    av_text_prepare(&size, display, 48);
    dx = -76;
    for (unsigned i = 0; i < 3; ++i, dx += 60)
        if (av_text_glyph(&out, &size, av_font_lookup(edit->initials[i]),
                          av_display_x(display, 320, dx), 205) != AV_TEXT_OK) return false;
    *writer = out;
    return true;
}
