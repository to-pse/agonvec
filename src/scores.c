/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Ranking and initials rules from AGONOIDS and AGONZONE src/highscore.c. */
#include <agonvec/scores.h>
#include <string.h>

bool av_scores_init(av_scores *table, av_score_entry *storage, size_t capacity)
{
    if (!table || !storage || !capacity || capacity > AV_SCORES_MAX_CAPACITY) return false;
    table->entries = storage;
    table->capacity = capacity;
    table->count = 0;
    return true;
}

bool av_scores_initial(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == ' ' || c == '.' || c == '-' || c == '!' ||
           c == '?' || c == '*' || c == '&';
}

bool av_scores_initials(const char initials[3])
{
    return initials && av_scores_initial(initials[0]) &&
           av_scores_initial(initials[1]) && av_scores_initial(initials[2]);
}

bool av_scores_valid(const av_scores *table)
{
    if (!table || !table->entries || !table->capacity || table->count > table->capacity)
        return false;
    const av_score_entry *p = table->entries;
    uint8_t left = table->count;
    if (!left) return true;
    for (;;) {
        if (!av_scores_initials(p->initials)) return false;
        /* In a non-increasing prefix only the minimum needs a zero check. */
        if (!--left) return p->score != 0;
        if (p[1].score > p->score) return false;
        ++p;
    }
}

int av_scores_rank(const av_scores *table, uint32_t score)
{
    if (!score) return AV_SCORES_ZERO;
    const av_score_entry *p = table->entries;
    uint8_t i = 0;
    while (i < table->count && score <= p->score) {
        ++p;
        ++i;
    }
    return i == table->capacity ? AV_SCORES_NO_RANK : i;
}

int av_scores_insert(av_scores *table, uint32_t score, const char initials[3])
{
    int rank = av_scores_rank(table, score);
    /* Successful ranks are 0..254. Reject negative results before narrowing. */
    if ((unsigned)rank >= AV_SCORES_MAX_CAPACITY) return rank;
    if (!av_scores_initials(initials)) return AV_SCORES_BAD_INITIALS;

    /* The initials may be borrowed from an entry about to move or drop. */
    char name[3];
    memcpy(name, initials, sizeof name);
    if (table->count < table->capacity) ++table->count;
    uint8_t last = table->count - 1;
    av_score_entry *slot = table->entries + last;
    while (last != (uint8_t)rank) {
        *slot = slot[-1];
        --slot;
        --last;
    }
    slot->score = score;
    memcpy(slot->initials, name, sizeof name);
    return rank;
}
