/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../scorecodec_cases.h"
#ifdef AGONVEC_SCORESTORE
#include "../../src/scorecodec_internal.h"
#endif
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

#define GAME "AGONZONE"
#define NEW VEC_HEADER GAME "\n"
#define PARTIAL "   ,4294967295\n .-,1\n!?*,1\n& A,1\n"
#define LONG_ID "NEW_GAME-1234567"
#define OIDS_CRLF "AGONOIDS-HIGHSCORES-1\r\n"

/* Saving classifies copies without a destination. Require the exact same
 * result as decoding, including the distinction between invalid and conflict. */
static av_scorecodec_result decode(av_scores *t, const char *game, const char *input,
                                   size_t size, av_score_format *format)
{
    av_scorecodec_result result = av_scorecodec_decode(t, game, input, size, format);
#ifdef AGONVEC_SCORESTORE
    av_score_format kind = AV_SCORE_FORMAT_AGONZONE;
    CHECK(av_scorecodec_read(NULL, game, input, size, &kind, t->capacity) == result);
    if (result == AV_SCORECODEC_OK) CHECK(kind == *format);
    else CHECK(kind == AV_SCORE_FORMAT_AGONZONE);
#endif
    return result;
}

/* Preserve an existing table, unused slots, guards and the format result
 * even for failures discovered at the very last entry. */
static void reject(const char *game, const char *input, size_t length, uint8_t capacity,
                   av_scorecodec_result expected)
{
    av_score_entry block[257], before[257];
    memset(block, 0x55, sizeof block);
    av_scores t;
    CHECK(av_scores_init(&t, block + 1, capacity));
    CHECK(av_scores_insert(&t, 99, "OLD") == 0);
    memcpy(before, block, sizeof before);
    av_score_format kind = AV_SCORE_FORMAT_AGONOIDS;
    av_scorecodec_result result = decode(&t, game, input, length, &kind);
    if (result != expected)
        fprintf(stderr, "length %zu: got %d, expected %d\n", length, result, expected);
    CHECK(result == expected && kind == AV_SCORE_FORMAT_AGONOIDS);
    CHECK(t.count == 1 && t.capacity == capacity && t.entries == block + 1);
    CHECK(!memcmp(before, block, sizeof before));
}

static void invalid(void)
{
    static const struct { const char *data; size_t length; } bad[] = {
        {SPAN(VEC_HEADER)}, {SPAN(VEC_HEADER "\n0\nEND\n")},
        {SPAN(VEC_HEADER "Agonzone\n0\nEND\n")}, {SPAN(VEC_HEADER "A B\n0\nEND\n")},
        {SPAN(VEC_HEADER LONG_ID "X\n0\nEND\n")}, {SPAN(VEC_HEADER "AGON\0ONE\n0\nEND\n")},
        {SPAN(NEW)}, {SPAN(NEW "\nEND\n")}, {SPAN(NEW "-1\nEND\n")},
        {SPAN(NEW "0x0\nEND\n")}, {SPAN(NEW "0000\nEND\n")},
        {SPAN(NEW "4294967296\nEND\n")}, {SPAN(NEW "1\nEND\n")},
        {SPAN(NEW "0\nAAA,1\nEND\n")}, {SPAN(NEW "1\nAAA,9\nBBB,8\nEND\n")},
        {SPAN(NEW "0\n")}, {SPAN(NEW "0\nEND")}, {SPAN(NEW "0\nend\n")},
        {SPAN(NEW "0\nEND\n\n")}, {SPAN(NEW "0\nEND\nEND\n")}, {SPAN(NEW "0\nEND\n\0")},
        {SPAN(NEW "0\nEND\nABC,1\n")}, {SPAN(NEW "0\r\nEND\n")},
        {SPAN(NEW "1\nAB,1\nEND\n")}, {SPAN(NEW "1\nABCD,1\nEND\n")},
        {SPAN(NEW "1\nAAA:1\nEND\n")}, {SPAN(NEW "1\nA\0B,1\nEND\n")},
        {SPAN(NEW "1\nA\tB,1\nEND\n")}, {SPAN(NEW "1\nABa,1\nEND\n")},
        {SPAN(NEW "1\nAAA,\nEND\n")}, {SPAN(NEW "1\nAAA,0\nEND\n")},
        {SPAN(NEW "1\nAAA,0000000000\nEND\n")}, {SPAN(NEW "1\nAAA,+1\nEND\n")},
        {SPAN(NEW "1\nAAA,-1\nEND\n")}, {SPAN(NEW "1\nAAA, 1\nEND\n")},
        {SPAN(NEW "1\nAAA,1 \nEND\n")}, {SPAN(NEW "1\nAAA,1\0\nEND\n")},
        {SPAN(NEW "1\nAAA,1\r\nEND\n")}, {SPAN(NEW "1\nAAA,1END\n")},
        {SPAN(NEW "1\nAAA,4294967296\nEND\n")}, {SPAN(NEW "1\nAAA,00000000001\nEND\n")},
        {SPAN(NEW "2\nAAA,2147483647\nBBB,2147483648\nEND\n")},
        {SPAN(ZONE_HEADER)}, {SPAN(ZONE_HEADER "\nEND\n")}, {SPAN(ZONE_HEADER "END\n!")},
        {SPAN(ZONE_HEADER "ABC,1\nXYZ,2\nEND\n")}, {SPAN(ZONE_HEADER "AAA,0\nEND\n")},
        {SPAN(ZONE_HEADER "ABC,00000000001\nEND\n")}, {SPAN(ZONE_HEADER "ABC,4294967296\nEND\n")},
        {SPAN(ZONE_HEADER "ABC,1\r\nEND\n")}, {SPAN(ZONE_HEADER "ABC,1\nEND\r\n")},
        {SPAN(OIDS_CRLF "ABC,1\r")}, {SPAN(OIDS_CRLF "ABC,1\r\r\n")},
        {SPAN(OIDS_CRLF "AB\r,1\n")}, {SPAN(OIDS_HEADER "ABC,1\r2\n")},
        {SPAN(OIDS_HEADER "ABC,\r\n")}, {SPAN(OIDS_CRLF "ABC,0\r\n")},
        {SPAN(OIDS_CRLF "ABC,+1\r\n")}, {SPAN(OIDS_CRLF "ABC,1 \r\n")},
        {SPAN(OIDS_CRLF "ABC,4294967296\r\n")}, {SPAN(OIDS_CRLF "ABC,00000000001\r\n")},
        {SPAN(OIDS_CRLF "ABC,8\r\nABa,7\r\n")}, {SPAN(OIDS_CRLF "ABC,8\nDEF,9\r\n")},
        {SPAN(OIDS_HEADER "ABC,1\r\nDEF,1")}, {SPAN(OIDS_CRLF "ABC,1\r\n\r\n")},
        {SPAN(OIDS_HEADER "END\n")}, {SPAN(OIDS_HEADER "\n")}, {SPAN(OIDS_HEADER "AAA,1")},
        {SPAN(OIDS_HEADER "AA/,1\n")}, {SPAN(OIDS_HEADER "ABC,1\nXYZ,2\n")},
        {SPAN(OIDS_HEADER "ABC,4294967296\n")}, {SPAN(OIDS_HEADER "ABC,00000000001\n")}
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        const char *game = !strncmp(bad[i].data, "AGONOIDS", 8) ? "AGONOIDS" : GAME;
        reject(game, bad[i].data, bad[i].length, 10, AV_SCORECODEC_INVALID_DATA);
    }
    reject(GAME, SPAN("UNKNOWN\n"), 10, AV_SCORECODEC_UNKNOWN_FORMAT);
    reject(GAME, SPAN("AGONVEC-HIGHSCORES-10\n" GAME "\n0\nEND\n"), 10, AV_SCORECODEC_UNKNOWN_FORMAT);
    reject(GAME, SPAN("AGONZONE-HIGHSCORES-2\nEND\n"), 10, AV_SCORECODEC_UNKNOWN_FORMAT);
    reject("AGONOIDS", SPAN("AGONOIDS-HIGHSCORES-1\r"), 10, AV_SCORECODEC_UNKNOWN_FORMAT);
    reject("AGONOIDS", SPAN("AGONOIDS-HIGHSCORES-1\r\r\n"), 10, AV_SCORECODEC_UNKNOWN_FORMAT);
    reject(GAME, SPAN("AGONZONE-HIGHSCORES-1\r\nEND\n"), 10, AV_SCORECODEC_UNKNOWN_FORMAT);
    reject("AGONOIDS", SPAN(VEC_HEADER "AGONOIDS\n1\nAAA,1\r\nEND\n"), 10,
           AV_SCORECODEC_INVALID_DATA);
    reject(GAME, SPAN(OIDS_CRLF), 10, AV_SCORECODEC_WRONG_GAME);
    reject("AGONOIDS", SPAN(ZONE_HEADER "END\n"), 10, AV_SCORECODEC_WRONG_GAME);
    reject(GAME, SPAN(OIDS_HEADER), 10, AV_SCORECODEC_WRONG_GAME);
    reject(GAME "2", SPAN(TOP_TEN), 10, AV_SCORECODEC_WRONG_GAME);
    reject("AGON", SPAN(TOP_TEN), 10, AV_SCORECODEC_WRONG_GAME);
    reject(GAME, SPAN(NEW "256\nEND\n"), 255, AV_SCORECODEC_TOO_MANY);
    reject(GAME, SPAN(TOP_TEN), 9, AV_SCORECODEC_TOO_MANY);
    reject(GAME, SPAN(ZONE_HEADER PARTIAL "END\n"), 3, AV_SCORECODEC_TOO_MANY);
    reject("AGONOIDS", SPAN(OIDS_HEADER TEN_ROWS "AAA,1\n"), 255, AV_SCORECODEC_TOO_MANY);
}

static void arguments(void)
{
    const char *ids[] = {NULL, "", "bad", "A B", "A.", "\n", "A\377", LONG_ID "1"};
    av_score_entry entry = {1, "ABC"};
    av_scores t = {&entry, 1, 1};
    char out[80];
    size_t written;
    memset(out, '?', sizeof out);
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
        reject(ids[i], SPAN(TOP_TEN), 10, AV_SCORECODEC_BAD_ARGUMENT);
        CHECK(av_scorecodec_encode(&t, ids[i], out, sizeof out, &written)
              == AV_SCORECODEC_BAD_ARGUMENT && !written);
    }
    reject(GAME, NULL, 0, 10, AV_SCORECODEC_BAD_ARGUMENT);
    reject(GAME, TOP_TEN, SIZE_MAX, 10, AV_SCORECODEC_BAD_ARGUMENT);
    CHECK(av_scorecodec_decode(NULL, GAME, SPAN(TOP_TEN), NULL) == AV_SCORECODEC_BAD_ARGUMENT);
    CHECK(av_scorecodec_encode(NULL, GAME, out, sizeof out, &written) == AV_SCORECODEC_BAD_ARGUMENT);
    CHECK(av_scorecodec_encode(&t, GAME, NULL, 0, &written) == AV_SCORECODEC_BAD_ARGUMENT);
    CHECK(av_scorecodec_encode(&t, GAME, out, sizeof out, NULL) == AV_SCORECODEC_BAD_ARGUMENT);
    CHECK(av_scorecodec_encode(&t, GAME, out, SIZE_MAX, &written) == AV_SCORECODEC_BAD_ARGUMENT);
    av_scores broken[] = {{NULL, 1, 0}, {&entry, 0, 0}, {&entry, 1, 2}};
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; ++i) {
        CHECK(av_scorecodec_encode(broken + i, GAME, out, sizeof out, &written)
              == AV_SCORECODEC_INVALID_TABLE && !written);
        CHECK(av_scorecodec_decode(broken + i, GAME, SPAN(NEW "0\nEND\n"), NULL)
              == AV_SCORECODEC_INVALID_TABLE);
    }
    av_score_entry rows[] = {{1, "AAA"}, {2, "BBB"}};
    av_scores bad = {rows, 2, 2};
    CHECK(av_scorecodec_encode(&bad, GAME, out, sizeof out, &written) == AV_SCORECODEC_INVALID_TABLE);
    rows[1].score = 0;
    CHECK(av_scorecodec_encode(&bad, GAME, out, sizeof out, &written) == AV_SCORECODEC_INVALID_TABLE);
    rows[1] = (av_score_entry){1, "ABc"};
    CHECK(av_scorecodec_encode(&bad, GAME, out, sizeof out, &written) == AV_SCORECODEC_INVALID_TABLE);
    for (size_t i = 0; i < sizeof out; ++i) CHECK(out[i] == '?');
}

static void cuts(const char *game, const char *input, size_t length, av_score_format kind)
{
    unsigned complete = 0;
    for (size_t n = 0; n <= length; ++n) {
        /* An allocation ending at the last input byte exposes overreads to ASan. */
        char *block = malloc(n + 1);
        CHECK(block);
        block[0] = '!';
        memcpy(block + 1, input, n);
        bool line = n && input[n - 1] == '\n';
        if (n == length || (kind == AV_SCORE_FORMAT_AGONOIDS && line)) {
            av_score_entry entries[10];
            av_scores t;
            av_score_format format;
            CHECK(av_scores_init(&t, entries, 10));
            CHECK(decode(&t, game, block + 1, n, &format) == AV_SCORECODEC_OK);
            CHECK(format == kind && av_scores_valid(&t));
            CHECK(t.count == (kind == AV_SCORE_FORMAT_AGONOIDS ? complete : 10));
        } else {
            size_t header = strchr(input, '\n') + 1 - input;
            reject(game, block + 1, n, 10, n < header ? AV_SCORECODEC_UNKNOWN_FORMAT
                                                     : AV_SCORECODEC_INVALID_DATA);
        }
        CHECK(block[0] == '!' && !memcmp(block + 1, input, n));
        if (line) ++complete;
        free(block);
    }
}

static void roundtrip(const char *game, const char *input, size_t length, av_score_format kind,
                      const char *canonical, size_t size, uint8_t capacity)
{
    av_score_entry rows[257], other[255];
    av_scores a, b;
    av_score_format format;
    char output[AV_SCORECODEC_BUFFER_SIZE(255) + 2];
    memset(rows, 0x55, sizeof rows);
    CHECK(av_scores_init(&a, rows + 1, capacity) && av_scores_init(&b, other, capacity));
    CHECK(av_scores_insert(&a, 42, "OLD") == 0);
    CHECK(decode(&a, game, input, length, &format) == AV_SCORECODEC_OK);
    CHECK(format == kind && av_scores_valid(&a));
    CHECK(size <= AV_SCORECODEC_BUFFER_SIZE(capacity));
    for (size_t n = 0; n <= size; ++n) {
        size_t used = SIZE_MAX;
        memset(output, '!', sizeof output);
        av_scorecodec_result rc = av_scorecodec_encode(&a, game, output + 1, n, &used);
        CHECK(output[0] == '!' && output[n + 1] == '!');
        if (n < size) CHECK(rc == AV_SCORECODEC_NO_SPACE && !used);
        else CHECK(rc == AV_SCORECODEC_OK && used == size && !memcmp(output + 1, canonical, size));
    }
    CHECK(av_scorecodec_decode(&b, game, output + 1, size, NULL) == AV_SCORECODEC_OK);
    CHECK(av_scores_valid(&b) && a.count == b.count);
    for (size_t i = 0; i < a.count; ++i)
        CHECK(a.entries[i].score == other[i].score && !memcmp(a.entries[i].initials, other[i].initials, 3));
    for (size_t i = 0; i < sizeof *rows; ++i) {
        CHECK(((unsigned char *)rows)[i] == 0x55);
        CHECK(((unsigned char *)&rows[capacity + 1])[i] == 0x55);
    }
}

static void legacy_endings(void)
{
    roundtrip("AGONOIDS", SPAN(OIDS_CRLF), AV_SCORE_FORMAT_AGONOIDS,
              SPAN(VEC_HEADER "AGONOIDS\n0\nEND\n"), 10);
    roundtrip("AGONOIDS", SPAN(OIDS_CRLF " A ,0000000042\n!&?,1\r\n"), AV_SCORE_FORMAT_AGONOIDS,
              SPAN(VEC_HEADER "AGONOIDS\n2\n A ,42\n!&?,1\nEND\n"), 10);

    /* Every combination of the eleven terminators, with ten-digit scores. */
    char text[184];
    for (unsigned mask = 0; mask < 2048; ++mask) {
        strcpy(text, mask & 1 ? OIDS_CRLF : OIDS_HEADER);
        size_t n = strlen(text);
        for (unsigned i = 0; i < 10; ++i) {
            int len = snprintf(text + n, sizeof text - n, "AB%u,4294967295%s", i,
                               (mask & (2u << i)) ? "\r\n" : "\n");
            CHECK(len == 15 || len == 16);
            n += len;
        }
        av_score_entry rows[10];
        av_scores t;
        av_score_format kind;
        CHECK(av_scores_init(&t, rows, 10));
        CHECK(decode(&t, "AGONOIDS", text, n, &kind) == AV_SCORECODEC_OK);
        CHECK(kind == AV_SCORE_FORMAT_AGONOIDS && t.count == 10);
        for (unsigned i = 0; i < 10; ++i)
            CHECK(rows[i].score == UINT32_MAX && !memcmp(rows[i].initials, "AB", 2) &&
                  rows[i].initials[2] == '0' + i);
    }
    CHECK(strlen(text) == 183);
    cuts("AGONOIDS", text, 183, AV_SCORE_FORMAT_AGONOIDS);
    reject("AGONOIDS", text, 183, 9, AV_SCORECODEC_TOO_MANY);
}

static void maximum(void)
{
    const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-!?*&";
    char text[AV_SCORECODEC_BUFFER_SIZE(255) + 1] = VEC_HEADER LONG_ID "\n255\n";
    size_t n = strlen(text);
    for (unsigned i = 0; i < 255; ++i) {
        int len = snprintf(text + n, sizeof text - n, "%c%c%c,%" PRIu32 "\n",
                           alphabet[i % 43], alphabet[(i + 1) % 43], alphabet[(i + 2) % 43],
                           UINT32_MAX - i / 2);
        CHECK(len == 15);
        n += len;
    }
    memcpy(text + n, "END\n", 4);
    n += 4;
    CHECK(n == 3871 && n == AV_SCORECODEC_BUFFER_SIZE(255));
    roundtrip(LONG_ID, text, n, AV_SCORE_FORMAT_AGONVEC, text, n, 255);
    reject(LONG_ID, text, n, 254, AV_SCORECODEC_TOO_MANY);
    text[n - 6] = 'X';
    reject(LONG_ID, text, n, 255, AV_SCORECODEC_INVALID_DATA);
}

int main(void)
{
    const char *failure = scorecodec_cases();
    if (failure) {
        fprintf(stderr, "scorecodec: %s\n", failure);
        return 1;
    }
    invalid();
    legacy_endings();
    arguments();
    cuts(GAME, SPAN(TOP_TEN), AV_SCORE_FORMAT_AGONVEC);
    cuts(GAME, SPAN(ZONE_HEADER TEN_ROWS "END\n"), AV_SCORE_FORMAT_AGONZONE);
    cuts("AGONOIDS", SPAN(OIDS_HEADER TEN_ROWS), AV_SCORE_FORMAT_AGONOIDS);
#define LEGACY(rows, count) \
    roundtrip(GAME, SPAN(ZONE_HEADER rows "END\n"), AV_SCORE_FORMAT_AGONZONE, \
              SPAN(NEW count "\n" rows "END\n"), 10); \
    roundtrip("AGONOIDS", SPAN(OIDS_HEADER rows), AV_SCORE_FORMAT_AGONOIDS, \
              SPAN(VEC_HEADER "AGONOIDS\n" count "\n" rows "END\n"), 10)
    LEGACY("", "0");
    LEGACY("AAA,1\n", "1");
    LEGACY(PARTIAL, "4");
    LEGACY(TEN_ROWS, "10");
    roundtrip("X", SPAN(VEC_HEADER "X\n000\nEND\n"), AV_SCORE_FORMAT_AGONVEC,
              SPAN(VEC_HEADER "X\n0\nEND\n"), 1);
    roundtrip(GAME, SPAN(NEW "001\n A ,0000000001\nEND\n"), AV_SCORE_FORMAT_AGONVEC,
              SPAN(NEW "1\n A ,1\nEND\n"), 1);
    roundtrip(LONG_ID, SPAN(VEC_HEADER LONG_ID "\n001\nAAA,4294967295\nEND\n"),
              AV_SCORE_FORMAT_AGONVEC, SPAN(VEC_HEADER LONG_ID "\n1\nAAA,4294967295\nEND\n"), 1);
    maximum();
    puts("scorecodec: OK");
    return 0;
}
