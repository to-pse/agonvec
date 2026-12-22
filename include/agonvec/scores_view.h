/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCORES_VIEW_H
#define AGONVEC_SCORES_VIEW_H

#include <agonvec/scores.h>
#include <agonvec/text_fields.h>

/* Ten places, 23 caption glyphs, 11 rank digits and up to 130 data glyphs. */
enum {
    AV_SCORES_VIEW_PLACES = 10,
    AV_SCORES_VIEW_BYTES = 164 * AV_TEXT_MAX_GLYPH_BYTES,
    AV_SCORES_VIEW_RESIDENT_BYTES = 164 * 12
};

/* Supply matching displays and fields of heights 32 and 12. Draw in the
 * current colour. The writer is committed only on complete success. */
bool av_scores_draw(av_plot_writer *w, const av_scores *scores,
                    const av_text_field *title, const av_text_field *body);

#endif
