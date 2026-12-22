/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCORECODEC_H
#define AGONVEC_SCORECODEC_H

#include <agonvec/scores.h>

enum { AV_SCORECODEC_GAME_MAX = 16 };
/* Covers both reading and writing, including a three-digit count field.
 * Pass a scores capacity (1..255). No trailing NUL is needed. */
#define AV_SCORECODEC_BUFFER_SIZE(capacity) (30u + AV_SCORECODEC_GAME_MAX + 15u * (capacity))

typedef enum {
    AV_SCORE_FORMAT_AGONVEC, AV_SCORE_FORMAT_AGONZONE, AV_SCORE_FORMAT_AGONOIDS
} av_score_format;

typedef enum {
    AV_SCORECODEC_OK, AV_SCORECODEC_BAD_ARGUMENT, AV_SCORECODEC_UNKNOWN_FORMAT,
    AV_SCORECODEC_WRONG_GAME, AV_SCORECODEC_INVALID_DATA, AV_SCORECODEC_TOO_MANY,
    AV_SCORECODEC_INVALID_TABLE, AV_SCORECODEC_NO_SPACE
} av_scorecodec_result;

/* Use separate, non-overlapping storage. Game is a terminated ASCII ID.
 * Keep input immutable throughout both passes. Failure leaves the initialized
 * table and optional format output untouched. */
av_scorecodec_result av_scorecodec_decode(av_scores *table, const char *game,
                                         const char *data, size_t length,
                                         av_score_format *format);

/* Writes only AGONVEC version 1. On failure *written is zero and output
 * bytes are unspecified. On success use exactly *written bytes. */
av_scorecodec_result av_scorecodec_encode(const av_scores *table, const char *game,
                                         char *data, size_t capacity, size_t *written);

#endif
