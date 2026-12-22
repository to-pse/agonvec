/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCOREEDIT_VIEW_H
#define AGONVEC_SCOREEDIT_VIEW_H

#include <agonvec/scoreedit.h>
#include <agonvec/text.h>

/* Fixed captions and caret, ten score digits, three initials, two timer digits. */
enum { AV_SCOREEDIT_VIEW_BYTES = 3012 + 15 * AV_TEXT_MAX_GLYPH_BYTES };

/* Append a complete editor in the current drawing colour. On insufficient
 * space return false without changing the committed list or pen. */
bool av_scoreedit_draw(av_plot_writer *writer, const av_display *display,
                       const av_scoreedit *edit, uint32_t score, av_tick now);

#endif
