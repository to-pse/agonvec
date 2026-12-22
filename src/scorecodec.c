/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Legacy grammars from AGONOIDS and AGONZONE src/highscore.c. */
#include <agonvec/scorecodec.h>
#include "scorecodec_internal.h"
#include <agonvec/decimal.h>
#include <string.h>

#define HEADER "AGONVEC-HIGHSCORES-1\n"
#define ZONE "AGONZONE-HIGHSCORES-1\n"
#define OIDS "AGONOIDS-HIGHSCORES-1"
#define FOOTER "END\n"
enum { HEADER_SIZE = sizeof HEADER - 1, LEGACY_SIZE = sizeof ZONE - 1,
       FOOTER_SIZE = sizeof FOOTER - 1, LEGACY_LIMIT = 10 };

/* The caller's ID ends in NUL, the file ID ends in LF. */
static size_t game_length(const char *s, size_t available, char terminator)
{
    for (uint8_t i = 0; i <= AV_SCORECODEC_GAME_MAX && available; ++i, --available) {
        char c = *s++;
        if (c == terminator) return i;
        if (!(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') &&
            c != '-' && c != '_') break;
    }
    return 0;
}

/* Only legacy AGONOIDS permits CRLF, independently on each line. */
static const char *after_eol(const char *p, const char *end, bool oids)
{
    if (oids && p != end && *p == '\r') ++p;
    return p != end && *p == '\n' ? p + 1 : NULL;
}

static bool number(const char **at, const char *end, unsigned digits, uint32_t *value, bool oids)
{
    const char *p = *at;
    while (p != end && *p != '\n' && *p != '\r') {
        if (!digits--) return false;
        ++p;
    }
    const char *next = after_eol(p, end, oids);
    if (!next || !av_decimal_u32(*at, p - *at, 0, UINT32_MAX, value)) return false;
    *at = next;
    return true;
}

/* First validate the entire span. Only then replay the same immutable
 * fields into caller storage, keeping ties in their original order. */
static av_scorecodec_result rows(av_scores *table, const char *start, const char *end,
                                 uint8_t limit, av_score_format kind)
{
    bool counted = kind == AV_SCORE_FORMAT_AGONVEC;
    av_score_entry *dest = NULL;
    for (;;) {
        const char *p = start;
        uint8_t n = 0;
        uint32_t previous = UINT32_MAX;
        while (p != end) {
            if (n == limit) return counted ? AV_SCORECODEC_INVALID_DATA : AV_SCORECODEC_TOO_MANY;
            if ((size_t)(end - p) < 6 || p[3] != ',') return AV_SCORECODEC_INVALID_DATA;
            const char *name = p;
            p += 4;
            uint32_t score;
            if (!number(&p, end, 10, &score, kind == AV_SCORE_FORMAT_AGONOIDS))
                return AV_SCORECODEC_INVALID_DATA;
            if (dest) {
                memcpy(dest->initials, name, 3);
                dest->score = score;
                ++dest;
            } else {
                if (!score || score > previous || !av_scores_initials(name))
                    return AV_SCORECODEC_INVALID_DATA;
                previous = score;
            }
            ++n;
        }
        if (counted && n != limit) return AV_SCORECODEC_INVALID_DATA;
        if (!table) return AV_SCORECODEC_OK;  /* Inspection stops before replay. */
        if (dest || !n) {
            table->count = n;
            return AV_SCORECODEC_OK;
        }
        dest = table->entries;
    }
}

#ifdef AGONVEC_SCORESTORE
av_scorecodec_result av_scorecodec_read(av_scores *table, const char *game,
                                       const char *data, size_t length,
                                       av_score_format *format, uint8_t capacity)
#else
av_scorecodec_result av_scorecodec_decode(av_scores *table, const char *game,
                                         const char *data, size_t length,
                                         av_score_format *format)
#endif
{
#ifndef AGONVEC_SCORESTORE
    const uint8_t capacity = 0;
#endif
    if ((!table && !capacity) || !game || !data || length > PTRDIFF_MAX)
        return AV_SCORECODEC_BAD_ARGUMENT;
    size_t id = game_length(game, AV_SCORECODEC_GAME_MAX + 1, '\0');
    if (!id) return AV_SCORECODEC_BAD_ARGUMENT;
    if (table && (!table->entries || !table->capacity || table->count > table->capacity))
        return AV_SCORECODEC_INVALID_TABLE;

    av_score_format kind;
    const char *p = data, *end = data + length;
    uint8_t limit = table ? table->capacity : capacity;
    if (length >= HEADER_SIZE && !memcmp(data, HEADER, HEADER_SIZE)) {
        kind = AV_SCORE_FORMAT_AGONVEC;
        p += HEADER_SIZE;
        size_t stored = game_length(p, end - p, '\n');
        if (!stored) return AV_SCORECODEC_INVALID_DATA;
        if (stored != id || memcmp(p, game, id)) return AV_SCORECODEC_WRONG_GAME;
        p += id + 1;
        uint32_t count;
        if (!number(&p, end, 3, &count, false)) return AV_SCORECODEC_INVALID_DATA;
        if (count > limit) return AV_SCORECODEC_TOO_MANY;
        limit = (uint8_t)count;
    } else {
        if (length >= LEGACY_SIZE && !memcmp(data, ZONE, LEGACY_SIZE)) {
            kind = AV_SCORE_FORMAT_AGONZONE;
            p += LEGACY_SIZE;
        } else {
            if (length < sizeof OIDS || memcmp(data, OIDS, sizeof OIDS - 1))
                return AV_SCORECODEC_UNKNOWN_FORMAT;
            p = after_eol(data + sizeof OIDS - 1, end, true);
            if (!p) return AV_SCORECODEC_UNKNOWN_FORMAT;
            kind = AV_SCORE_FORMAT_AGONOIDS;
        }
        if (id != 8 || memcmp(data, game, 8)) return AV_SCORECODEC_WRONG_GAME;
        if (limit > LEGACY_LIMIT) limit = LEGACY_LIMIT;
    }
    if (kind != AV_SCORE_FORMAT_AGONOIDS) {
        if ((size_t)(end - p) < FOOTER_SIZE) return AV_SCORECODEC_INVALID_DATA;
        end -= FOOTER_SIZE;
        if (memcmp(end, FOOTER, FOOTER_SIZE)) return AV_SCORECODEC_INVALID_DATA;
    }
    av_scorecodec_result result = rows(table, p, end, limit, kind);
    if (result == AV_SCORECODEC_OK && format) *format = kind;
    return result;
}

#ifdef AGONVEC_SCORESTORE
av_scorecodec_result av_scorecodec_decode(av_scores *table, const char *game,
                                         const char *data, size_t length,
                                         av_score_format *format)
{
    return av_scorecodec_read(table, game, data, length, format, 0);
}

size_t av_scorecodec_bound(const char *game, uint8_t capacity)
{
    size_t id = game_length(game, AV_SCORECODEC_GAME_MAX + 1, '\0');
    return id ? AV_SCORECODEC_BUFFER_SIZE(capacity) - AV_SCORECODEC_GAME_MAX + id : 0;
}
#endif

/* Use the output itself as digit scratch, then reverse just this field. */
static char *put_number(char *p, const char *end, uint32_t value)
{
    char *first = p;
    do {
        if (p == end) return NULL;
        *p++ = '0' + value % 10;
        value /= 10;
    } while (value);
    if (p == end) return NULL;
    char *last = p - 1;
    while (first < last) {
        char tmp = *first;
        *first++ = *last;
        *last-- = tmp;
    }
    *p++ = '\n';
    return p;
}

av_scorecodec_result av_scorecodec_encode(const av_scores *table, const char *game,
                                         char *data, size_t capacity, size_t *written)
{
    if (!written) return AV_SCORECODEC_BAD_ARGUMENT;
    *written = 0;
    if (!table || !game || !data || capacity > PTRDIFF_MAX) return AV_SCORECODEC_BAD_ARGUMENT;
    size_t id = game_length(game, AV_SCORECODEC_GAME_MAX + 1, '\0');
    if (!id) return AV_SCORECODEC_BAD_ARGUMENT;
    if (!av_scores_valid(table)) return AV_SCORECODEC_INVALID_TABLE;

    /* Reserve the footer; check each variable-width field for an exact fit. */
    if (capacity < HEADER_SIZE + id + 1 + 2 + FOOTER_SIZE) return AV_SCORECODEC_NO_SPACE;
    char *p = data;
    const char *end = data + capacity - FOOTER_SIZE;
    memcpy(p, HEADER, HEADER_SIZE);
    p += HEADER_SIZE;
    memcpy(p, game, id);
    p += id;
    *p++ = '\n';
    p = put_number(p, end, table->count);
    if (!p) return AV_SCORECODEC_NO_SPACE;
    const av_score_entry *entry = table->entries;
    for (uint8_t left = table->count; left; --left, ++entry) {
        if ((size_t)(end - p) < 6) return AV_SCORECODEC_NO_SPACE;
        memcpy(p, entry->initials, 3);
        p[3] = ',';
        p = put_number(p + 4, end, entry->score);
        if (!p) return AV_SCORECODEC_NO_SPACE;
    }
    memcpy(p, FOOTER, FOOTER_SIZE);
    *written = (p - data) + FOOTER_SIZE;
    return AV_SCORECODEC_OK;
}
