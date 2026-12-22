/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCORES_H
#define AGONVEC_SCORES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { AV_SCORES_MAX_CAPACITY = 255 };

/* Both games cycle through the valid initials in this order. */
#define AV_SCORES_ALPHABET "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-!?*&"

typedef struct {
    uint32_t score;
    char initials[3];  /* exactly three bytes, no terminator */
} av_score_entry;

/* Caller-owned storage. Treat the fields and occupied prefix as read-only. */
typedef struct {
    av_score_entry *entries;
    uint8_t capacity, count;
} av_scores;

/* Failure leaves the previous table intact. Storage is not cleared. */
bool av_scores_init(av_scores *table, av_score_entry *storage, size_t capacity);
bool av_scores_initial(char c);
bool av_scores_initials(const char initials[3]);
bool av_scores_valid(const av_scores *table);

/* Rank and insert return a zero-based index on success, negative on failure.
 * Insert always ranks against the current table. Equal scores stay ahead. */
enum { AV_SCORES_NO_RANK = -1, AV_SCORES_ZERO = -2, AV_SCORES_BAD_INITIALS = -3 };
int av_scores_rank(const av_scores *table, uint32_t score);
int av_scores_insert(av_scores *table, uint32_t score, const char initials[3]);

/* Borrow until the next successful insertion or reinitialization. */
static inline const av_score_entry *av_scores_at(const av_scores *table, size_t index)
{
    return index < table->count ? table->entries + index : NULL;
}

#endif
