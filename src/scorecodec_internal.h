/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCORECODEC_INTERNAL_H
#define AGONVEC_SCORECODEC_INTERNAL_H

#include <agonvec/scorecodec.h>

/* Store-only operations. A zero bound means an invalid game ID. */
size_t av_scorecodec_bound(const char *game, uint8_t capacity);
/* A null table with a nonzero capacity validates without publishing. */
av_scorecodec_result av_scorecodec_read(av_scores *table, const char *game,
                                       const char *data, size_t length,
                                       av_score_format *format, uint8_t capacity);

#endif
