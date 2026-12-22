/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE show_scores and AGONOIDS menu_render. */
#include <agonvec/scores_view.h>

bool av_scores_draw(av_plot_writer *w, const av_scores *scores,
                    const av_text_field *title, const av_text_field *body)
{
    if (title->size.metrics.height != 32 || body->size.metrics.height != 12 ||
        title->size.display.wide != body->size.display.wide) return false;
    av_plot_writer out = *w;
    av_text_layout line = {320, 25, 0, AV_ANCHOR_CENTER, AV_ANCHOR_START, AV_TEXT_SKIP};
#define LABEL(field, s) (av_text_field_write(&out, field, &line, s, sizeof(s) - 1) == AV_TEXT_OK)
    if (!LABEL(title, "HIGH SCORES")) return false;
    line.y = 74;
    line.dx = -162;
    if (!LABEL(body, "RANK")) return false;
    line.dx = -50;
    if (!LABEL(body, "NAME")) return false;
    line.dx = 140;
    if (!LABEL(body, "SCORE")) return false;
    line.y = 110;
    static const char ranks[] = "12345678910";
    for (unsigned i = 0; i < AV_SCORES_VIEW_PLACES && i < scores->capacity; ++i, line.y += 32) {
        const av_score_entry *row = av_scores_at(scores, i);
        line.horizontal = AV_ANCHOR_CENTER;
        line.dx = -162;
        if (av_text_field_write(&out, body, &line, ranks + i, i == 9 ? 2 : 1) != AV_TEXT_OK)
            return false;
        line.dx = -50;
        if (av_text_field_write(&out, body, &line, row ? row->initials : "---", 3) != AV_TEXT_OK)
            return false;
        line.horizontal = AV_ANCHOR_END;
        line.dx = 178;
        if (row) {
            if (av_text_field_number(&out, body, &line, row->score, 6) != AV_TEXT_OK) return false;
        } else if (!LABEL(body, "------")) return false;
    }
#undef LABEL
    *w = out;
    return true;
}
