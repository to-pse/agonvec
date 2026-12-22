/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../scores_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static void initials(void)
{
    static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-!?*&";
    CHECK(!av_scores_initials(NULL));
    for (unsigned byte = 0; byte < 256; ++byte) {
        bool valid = memchr(allowed, byte, sizeof allowed - 1) != NULL;
        CHECK(av_scores_initial((char)byte) == valid);
        for (size_t i = 0; i < 3; ++i) {
            char name[3] = {'A', '1', ' '};
            name[i] = (char)byte;
            CHECK(av_scores_initials(name) == valid);
        }
    }
    CHECK(av_scores_initials("   ") && av_scores_initials(" X "));
}

static void initialization(void)
{
    av_score_entry entries[10], before[10], single[1];
    av_scores a, b;
    memset(entries, 0x5a, sizeof entries);
    memcpy(before, entries, sizeof entries);
    CHECK(av_scores_init(&a, entries, 10) && av_scores_valid(&a));
    CHECK(!a.count && a.capacity == 10 && !memcmp(entries, before, sizeof entries));
    CHECK(av_scores_rank(&a, 0) == AV_SCORES_ZERO && av_scores_rank(&a, 1) == 0);
    CHECK(av_scores_insert(&a, 100, " A ") == 0);
    memcpy(before, entries, sizeof entries);
    CHECK(!av_scores_init(NULL, entries, 10));
    CHECK(!av_scores_init(&a, NULL, 10));
    CHECK(!av_scores_init(&a, single, 0));
    CHECK(!av_scores_init(&a, entries, 256));
    CHECK(!av_scores_init(&a, entries, SIZE_MAX));
    CHECK(a.entries == entries && a.count == 1 && a.capacity == 10);
    CHECK(av_scores_init(&b, single, 1) && av_scores_insert(&b, 1, "   ") == 0);
    CHECK(av_scores_rank(&b, 1) == AV_SCORES_NO_RANK && av_scores_at(&b, 0) == single);
    CHECK(av_scores_insert(&b, UINT32_MAX, "MAX") == 0 && b.count == 1);
    CHECK(av_scores_insert(&b, UINT32_MAX, "TIE") == AV_SCORES_NO_RANK);
    CHECK(!memcmp(single->initials, "MAX", 3) && single->score == UINT32_MAX);
    CHECK(av_scores_insert(&a, 200, NULL) == AV_SCORES_BAD_INITIALS);
    CHECK(av_scores_insert(&a, 200, "aBC") == AV_SCORES_BAD_INITIALS);
    CHECK(av_scores_insert(&a, 200, " \n ") == AV_SCORES_BAD_INITIALS);
    CHECK(av_scores_insert(&a, 200, "XY\377") == AV_SCORES_BAD_INITIALS);
    CHECK(a.count == 1 && !memcmp(entries, before, sizeof entries));
    CHECK(av_scores_init(&a, entries, 10) && !a.count && !av_scores_at(&a, 0));
    CHECK(!memcmp(entries, before, sizeof entries) && b.count == 1 && av_scores_valid(&b));
}

static void validation(void)
{
    av_score_entry entries[] = {{9, "ABC"}, {9, "   "}, {3, "XYZ"}, {0, "bad"}};
    av_scores t = {entries, 4, 3};
    CHECK(av_scores_valid(&t));  /* unused final slot is ignored */
    CHECK(!av_scores_valid(NULL));
    av_scores invalid = {NULL, 1, 0};
    CHECK(!av_scores_valid(&invalid));
    invalid = (av_scores){entries, 0, 0};
    CHECK(!av_scores_valid(&invalid));
    invalid = (av_scores){entries, 4, 5};
    CHECK(!av_scores_valid(&invalid));
    for (size_t i = 0; i < t.count; ++i) {
        av_score_entry saved = entries[i];
        entries[i].score = 0;
        CHECK(!av_scores_valid(&t) && entries[i].score == 0);
        entries[i] = saved;
        entries[i].initials[i] = '\0';
        CHECK(!av_scores_valid(&t) && entries[i].initials[i] == '\0');
        entries[i] = saved;
    }
    entries[2].score = UINT32_MAX;
    CHECK(!av_scores_valid(&t) && entries[2].score == UINT32_MAX && t.count == 3);
}

static void ties(void)
{
    av_score_entry entries[5];
    av_scores t;
    CHECK(av_scores_init(&t, entries, 5));
    CHECK(av_scores_insert(&t, 1000, "AAA") == 0);
    CHECK(av_scores_insert(&t, 800, "BBB") == 1);
    CHECK(av_scores_insert(&t, 800, "CCC") == 2);
    CHECK(av_scores_insert(&t, 500, "DDD") == 3);
    CHECK(av_scores_rank(&t, 800) == 3);
    CHECK(av_scores_insert(&t, 800, "EEE") == 3);
    CHECK(av_scores_rank(&t, 800) == 4);
    CHECK(av_scores_insert(&t, 900, "FFF") == 1);
    /* A previous qualification cannot authorize a now-displaced tie. */
    CHECK(av_scores_insert(&t, 800, "GGG") == AV_SCORES_NO_RANK);
    CHECK(t.count == 5 && !memcmp(entries[2].initials, "BBB", 3) &&
          !memcmp(entries[3].initials, "CCC", 3) && !memcmp(entries[4].initials, "EEE", 3));
    CHECK(av_scores_rank(&t, 950) == 1);
    CHECK(av_scores_insert(&t, 980, av_scores_at(&t, 4)->initials) == 1);
    CHECK(!memcmp(entries[1].initials, "EEE", 3));
    CHECK(av_scores_insert(&t, 950, "HHH") == 2);
    CHECK(av_scores_valid(&t));
}

/* Independent reference: append even to a full list, bubble the new tail
 * up by strict adjacent swaps, then truncate. The extra slot is test-only. */
static int reference(av_score_entry *list, size_t *count, size_t capacity,
                     uint32_t score, const char name[3])
{
    if (!score) return AV_SCORES_ZERO;
    size_t i = *count;
    list[i].score = score;
    memcpy(list[i].initials, name, 3);
    while (i && list[i].score > list[i - 1].score) {
        av_score_entry tmp = list[i];
        list[i] = list[i - 1];
        list[--i] = tmp;
    }
    if (*count < capacity) ++*count;
    return i == capacity ? AV_SCORES_NO_RANK : (int)i;
}

static void sequence(size_t capacity)
{
    static const uint32_t limits[] = {
        0, 1, 0x007fffff, 0x00800000, 0x00ffffff, 0x01000000,
        0x7fffffff, 0x80000000, UINT32_MAX
    };
    av_score_entry block[257], before[257], expected[256];
    av_scores t;
    size_t count = 0;
    uint32_t seed = 13;
    memset(block, 0xa5, sizeof block);
    CHECK(av_scores_init(&t, block + 1, capacity));
    for (size_t n = 0; n < capacity + 2048; ++n) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t score = seed;
        /* First fill with ties, then force a maximal shift. */
        if (n < capacity) score = 1;
        else if (n == capacity) score = UINT32_MAX;
        else if (n % 2) score = limits[(n / 2) % (sizeof limits / sizeof limits[0])];
        const char name[3] = {'A' + n / 676, 'A' + n / 26 % 26, 'A' + n % 26};
        int rank = reference(expected, &count, capacity, score, name);
        size_t old_count = t.count;
        memcpy(before, block, sizeof block);
        CHECK(av_scores_rank(&t, score) == rank && t.count == old_count);
        CHECK(!memcmp(block, before, sizeof block));
        CHECK(av_scores_insert(&t, score, name) == rank);
        CHECK(t.count == count && t.capacity == capacity && t.entries == block + 1);
        CHECK(!av_scores_at(&t, count) && !av_scores_at(&t, SIZE_MAX) && av_scores_valid(&t));
        for (size_t i = 0; i < count; ++i) {
            const av_score_entry *entry = av_scores_at(&t, i);
            CHECK(entry == &block[i + 1] && entry->score == expected[i].score &&
                  !memcmp(entry->initials, expected[i].initials, 3));
        }
        /* No writes before the insertion point, beyond the occupied prefix
         * or anywhere at all for a rejection. Includes both guard entries. */
        size_t prefix = rank < 0 ? 257 : (size_t)rank + 1;
        CHECK(!memcmp(block, before, prefix * sizeof *block));
        CHECK(!memcmp(block + count + 1, before + count + 1, (256 - count) * sizeof *block));
    }
}

int main(void)
{
    const char *failure = scores_cases();
    if (failure) {
        fprintf(stderr, "scores: %s\n", failure);
        return 1;
    }
    initials();
    initialization();
    validation();
    ties();
    sequence(1);
    sequence(2);
    sequence(5);
    sequence(10);
    sequence(127);
    sequence(255);
    puts("scores: OK");
    return 0;
}
