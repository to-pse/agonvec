/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_SCORES_CASES_H
#define AGONVEC_TEST_SCORES_CASES_H

#include <agonvec/scores.h>
#include <string.h>

/* Fixed top ten crossing the ADL sign, width and 32-bit sign boundaries. */
static const char *scores_cases(void)
{
    static const struct {
        uint32_t score;
        char initials[3];
        uint8_t rank;
    } input[] = {
        {1, "ONE", 0}, {0x00ffffffUL, "24M", 0}, {0x00800000UL, "MID", 1},
        {0x007fffffUL, "LOW", 2}, {0x01000000UL, "25B", 0}, {0x7fffffffUL, "31M", 0},
        {0x80000000UL, "A! ", 0}, {0x80000000UL, "B? ", 1}, {2, "TWO", 7},
        {1, "   ", 9}, {UINT32_MAX, "MAX", 0}, {0x80000000UL, " C&", 3},
        {0x01000000UL, "E*.", 6}
    };
    static const av_score_entry expected[] = {
        {UINT32_MAX, "MAX"}, {0x80000000UL, "A! "}, {0x80000000UL, "B? "},
        {0x80000000UL, " C&"}, {0x7fffffffUL, "31M"}, {0x01000000UL, "25B"},
        {0x01000000UL, "E*."}, {0x00ffffffUL, "24M"}, {0x00800000UL, "MID"},
        {0x007fffffUL, "LOW"}
    };
    struct {
        uint8_t before[8];
        av_score_entry storage[10];
        uint8_t after[8];
    } block;
    memset(&block, 0xa5, sizeof block);
    av_scores t;
    if (!av_scores_init(&t, block.storage, 10) || t.count || t.capacity != 10 ||
        av_scores_at(&t, 0) || !av_scores_valid(&t)) return "empty";
    if (av_scores_init(&t, block.storage, 256) || av_scores_init(&t, block.storage, 0) ||
        t.capacity != 10 || t.count) return "capacity";
    for (size_t i = 0; i < sizeof input / sizeof input[0]; ++i) {
        if (av_scores_rank(&t, input[i].score) != input[i].rank) return "rank";
        int r = av_scores_insert(&t, input[i].score, input[i].initials);
        if (r != input[i].rank || t.count != (i < 10 ? i + 1 : 10)) return "insert";
        const av_score_entry *p = av_scores_at(&t, r);
        if (!p || p->score != input[i].score || memcmp(p->initials, input[i].initials, 3) ||
            !av_scores_valid(&t)) return "entry";
    }
    if (av_scores_rank(&t, 0) != AV_SCORES_ZERO ||
        av_scores_insert(&t, 0, "NO!") != AV_SCORES_ZERO ||
        av_scores_insert(&t, 1, "NO!") != AV_SCORES_NO_RANK ||
        av_scores_insert(&t, 0x007fffffUL, "TIE") != AV_SCORES_NO_RANK ||
        av_scores_insert(&t, UINT32_MAX, "aBC") != AV_SCORES_BAD_INITIALS ||
        av_scores_insert(&t, UINT32_MAX, "A\0B") != AV_SCORES_BAD_INITIALS ||
        av_scores_insert(&t, UINT32_MAX, "XY/") != AV_SCORES_BAD_INITIALS) return "reject";
    if (t.count != 10 || t.capacity != 10 || t.entries != block.storage ||
        av_scores_at(&t, 10) || !av_scores_valid(&t)) return "state";
    for (size_t i = 0; i < 10; ++i) {
        const av_score_entry *p = av_scores_at(&t, i);
        if (p != &block.storage[i] || p->score != expected[i].score ||
            memcmp(p->initials, expected[i].initials, 3)) return "order";
    }
    for (size_t i = 0; i < sizeof block.before; ++i)
        if (block.before[i] != 0xa5 || block.after[i] != 0xa5) return "guard";
    return NULL;
}

#endif
