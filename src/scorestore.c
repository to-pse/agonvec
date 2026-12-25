/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Recovery order and rotation adapted from AGONZONE src/highscore.c. */
#include <agonvec/scorestore.h>
#include "scorecodec_internal.h"
#include <agon/mos.h>
#include <string.h>

enum { PRIMARY, BACKUP, TEMPORARY, COPIES };

/* Reject simple ASCII case aliases. The caller must rule out other aliases. */
static bool same_path(const char *a, const char *b)
{
    for (;;) {
        char x = *a++, y = *b++;
        if (x >= 'a' && x <= 'z') x -= 'a' - 'A';
        if (y >= 'a' && y <= 'z') y -= 'a' - 'A';
        if (x != y) return false;
        if (!x) return true;
    }
}

static av_scorestore_result check(const av_scorestore *s, const av_scores *t)
{
    if (!s || !t || !s->buffer || s->size > PTRDIFF_MAX || !s->game ||
        !s->primary || !*s->primary || !s->backup || !*s->backup ||
        !s->temporary || !*s->temporary ||
        same_path(s->primary, s->backup) || same_path(s->primary, s->temporary) ||
        same_path(s->backup, s->temporary)) return AV_SCORESTORE_BAD_ARGUMENT;
    if (!t->entries || !t->capacity || t->count > t->capacity)
        return AV_SCORESTORE_INVALID_TABLE;
    size_t bound = av_scorecodec_bound(s->game, t->capacity);
    if (!bound) return AV_SCORESTORE_BAD_ARGUMENT;
    return s->size < bound ? AV_SCORESTORE_NO_SPACE : AV_SCORESTORE_OK;
}

/* Close before decoding: even a close failure must leave the table intact. */
static av_scorestore_result read_copy(const av_scorestore *s, const char *path,
                                      av_scores *table, av_score_format *format,
                                      uint8_t capacity)
{
    FIL file;
    uint8_t rc = ffs_fopen(&file, path, FA_READ);
    if (rc != FR_OK) return rc == FR_NO_FILE ? AV_SCORESTORE_MISSING : AV_SCORESTORE_IO_ERROR;
    size_t n = ffs_fread(&file, s->buffer, s->size);
    bool eof = ffs_feof(&file);
    bool error = ffs_ferror(&file) != FR_OK;
    if (ffs_fclose(&file) != FR_OK || error || n > s->size) return AV_SCORESTORE_IO_ERROR;
    if (!eof) return n == s->size ? AV_SCORESTORE_CONFLICT : AV_SCORESTORE_IO_ERROR;

    av_scorecodec_result result = av_scorecodec_read(table, s->game, s->buffer, n,
                                                    format, capacity);
    if (result == AV_SCORECODEC_OK) return AV_SCORESTORE_OK;
    if (result == AV_SCORECODEC_WRONG_GAME || result == AV_SCORECODEC_TOO_MANY)
        return AV_SCORESTORE_CONFLICT;
    return AV_SCORESTORE_INVALID;
}

av_scorestore_result av_scorestore_load(const av_scorestore *s, av_scores *t,
                                        av_score_format *format)
{
    return av_scorestore_load_ex(s, t, format, NULL);
}

av_scorestore_result av_scorestore_load_ex(const av_scorestore *s, av_scores *t,
                                           av_score_format *format, bool *had_io_error)
{
    if (had_io_error) *had_io_error = false;
    av_scorestore_result result = check(s, t);
    if (result != AV_SCORESTORE_OK) return result;
    const char *paths[] = {s->primary, s->backup, s->temporary};
    result = AV_SCORESTORE_MISSING;
    for (uint8_t i = 0; i < COPIES; ++i) {
        av_scorestore_result r = read_copy(s, paths[i], t, format, t->capacity);
        if (r == AV_SCORESTORE_OK) return AV_SCORESTORE_PRIMARY + i;
        if (r == AV_SCORESTORE_IO_ERROR) {
            if (had_io_error) *had_io_error = true;
            result = r;
        } else if (r != AV_SCORESTORE_MISSING && result == AV_SCORESTORE_MISSING)
            result = AV_SCORESTORE_INVALID;
    }
    return result;
}

/* Keep the FIL and verification block off the classification/codec stack. */
#ifdef __clang__
__attribute__((noinline))
#endif
static av_scorestore_result stage(const av_scorestore *s, size_t length)
{
    FIL file;
    if (ffs_fopen(&file, s->temporary, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
        return AV_SCORESTORE_WRITE_FAILED;
    size_t n = ffs_fwrite(&file, s->buffer, length);
    bool error = ffs_ferror(&file) != FR_OK;
    if (ffs_fclose(&file) != FR_OK || error || n != length) return AV_SCORESTORE_WRITE_FAILED;

    if (ffs_fopen(&file, s->temporary, FA_READ) != FR_OK) return AV_SCORESTORE_VERIFY_FAILED;
    char block[32];
    const char *p = s->buffer;
    while (length) {
        n = length < sizeof block ? length : sizeof block;
        if (ffs_fread(&file, block, n) != n || memcmp(block, p, n)) break;
        length -= n;
        p += n;
    }
    error = length || !ffs_feof(&file) || ffs_ferror(&file) != FR_OK;
    if (ffs_fclose(&file) != FR_OK || error) return AV_SCORESTORE_VERIFY_FAILED;
    return AV_SCORESTORE_OK;
}

/* FatFS rename requires a vacant destination. The source remains protected
 * while removing the old backup. */
static bool protect(const av_scorestore *s, const char *source, av_scorestore_result backup)
{
    if (backup != AV_SCORESTORE_MISSING && ffs_unlink(s->backup) != FR_OK) return false;
    return ffs_rename(source, s->backup) == FR_OK;
}

av_scorestore_result av_scorestore_save(const av_scorestore *s, const av_scores *t)
{
    av_scorestore_result result = check(s, t);
    if (result != AV_SCORESTORE_OK) return result;
    if (!av_scores_valid(t)) return AV_SCORESTORE_INVALID_TABLE;

    /* Reclassify on every attempt, including retries after interrupted saves. */
    const char *paths[] = {s->primary, s->backup, s->temporary};
    av_scorestore_result state[COPIES];
    for (uint8_t i = 0; i < COPIES; ++i) {
        result = read_copy(s, paths[i], NULL, NULL, t->capacity);
        if (result == AV_SCORESTORE_IO_ERROR || result == AV_SCORESTORE_CONFLICT) return result;
        state[i] = result;
    }
    size_t length;
    if (av_scorecodec_encode(t, s->game, s->buffer, s->size, &length) != AV_SCORECODEC_OK)
        return AV_SCORESTORE_INVALID_TABLE;
    bool rotate = state[PRIMARY] == AV_SCORESTORE_OK;
    if (!rotate && state[BACKUP] != AV_SCORESTORE_OK && state[TEMPORARY] == AV_SCORESTORE_OK &&
        !protect(s, s->temporary, state[BACKUP])) return AV_SCORESTORE_PROTECT_FAILED;

    result = stage(s, length);
    if (result != AV_SCORESTORE_OK) return result;
    if (rotate) {
        if (!protect(s, s->primary, state[BACKUP])) return AV_SCORESTORE_ROTATE_FAILED;
    } else if (state[PRIMARY] == AV_SCORESTORE_INVALID && ffs_unlink(s->primary) != FR_OK) {
        return AV_SCORESTORE_ROTATE_FAILED;
    }
    if (ffs_rename(s->temporary, s->primary) == FR_OK) return AV_SCORESTORE_OK;
    if (!rotate) return AV_SCORESTORE_INSTALL_FAILED;
    /* Restore only the primary just moved. Never consume a fallback backup. */
    return ffs_rename(s->backup, s->primary) == FR_OK
        ? AV_SCORESTORE_RESTORED : AV_SCORESTORE_RESTORE_FAILED;
}
