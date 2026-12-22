/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_CSV_H
#define AGONVEC_CSV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AV_CSV_LINE_MAX 4095
#define AV_CSV_PATH_MAX 127

typedef enum {
    AV_CSV_OK, AV_CSV_DISABLED, AV_CSV_ARG, AV_CSV_TOKEN, AV_CSV_FIELDS,
    AV_CSV_SPACE, AV_CSV_RANGE, AV_CSV_EMIT, AV_CSV_STAT, AV_CSV_NUMBER_LIMIT,
    AV_CSV_COLLISION, AV_CSV_CREATE, AV_CSV_WRITE, AV_CSV_SHORT_WRITE,
    AV_CSV_CLOSE, AV_CSV_VERIFY
} av_csv_status;

typedef struct {
    char *buf;
    size_t cap, used;
    uint16_t fields;
    av_csv_status error;
} av_csv_writer;

/* Begin resets the first error. Only a successful finish yields a line.
 * String limits exclude NUL. The finished byte count includes LF, not NUL. */
bool av_csv_begin(av_csv_writer *w, char *buf, size_t cap);
bool av_csv_empty(av_csv_writer *w);
bool av_csv_token(av_csv_writer *w, const char *s, size_t max_bytes);
bool av_csv_uint(av_csv_writer *w, uint32_t n);
bool av_csv_finish(av_csv_writer *w, uint16_t expected, size_t *bytes);

/* Emit fields only, once per row, with a one-based index. */
typedef bool (*av_csv_emit)(av_csv_writer *w, const void *ctx, uint8_t index);
typedef struct {
    const char *directory, *stem, *header; /* Absolute directory, stem, header with LF. */
    uint8_t fields, row_count;
    av_csv_emit emit;
    const void *ctx;
} av_csv_job;

typedef struct {
    uint32_t file_number, written_bytes; /* Candidate or zero; includes partial writes. */
    uint8_t rows_written, failed_row, fs_code, close_code;
    bool fs_valid, close_attempted, created;
} av_csv_result;

/* Synchronous create-new. All storage is borrowed and must be disjoint.
 * path retains the selected name. Only AV_CSV_OK confirms close and size.
 * On failure a created file is retained; see docs/csv.md. */
av_csv_status av_csv_save_new(const av_csv_job *job, char *path, size_t path_cap,
                              char *work, size_t capacity, av_csv_result *out);

#endif
