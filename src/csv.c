/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/csv.h>
#include <string.h>

#include "csv_mos.h"

static bool fail(av_csv_writer *w, av_csv_status error)
{
    w->error = error;
    return false;
}

bool av_csv_begin(av_csv_writer *w, char *buf, size_t cap)
{
    if (!w) return false;
    w->buf = buf;
    w->cap = cap > AV_CSV_LINE_MAX + 1 ? AV_CSV_LINE_MAX + 1 : cap;
    w->used = 0;
    w->fields = 0;
    w->error = AV_CSV_OK;
    if (!buf) return fail(w, AV_CSV_ARG);
    return cap >= 2 || fail(w, AV_CSV_SPACE);
}

static bool field(av_csv_writer *w, const char *s, size_t n)
{
    if (!w || w->error) return false;
    if (!w->buf) return fail(w, AV_CSV_ARG);
    size_t needed = n + (w->fields != 0);
    if (needed + 2 > w->cap - w->used) return fail(w, AV_CSV_SPACE);
    if (w->fields++) w->buf[w->used++] = ',';
    if (n) memcpy(w->buf + w->used, s, n);
    w->used += n;
    return true;
}

bool av_csv_empty(av_csv_writer *w)
{
    return field(w, NULL, 0);
}

static bool name_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
}

static bool token_char(char c)
{
    /* A chain of comparisons triggers an unsupported i22 mask in agondev 0.23. */
    return name_char(c) || (c && strchr(":+/@=;", c));
}

bool av_csv_token(av_csv_writer *w, const char *s, size_t max_bytes)
{
    if (!w || w->error) return false;
    if (!s) return fail(w, AV_CSV_ARG);
    size_t n = 0;
    while (s[n]) {
        if (n == max_bytes || !token_char(s[n])) return fail(w, AV_CSV_TOKEN);
        if (n == AV_CSV_LINE_MAX - 1) return fail(w, AV_CSV_RANGE);
        ++n;
    }
    return n ? field(w, s, n) : fail(w, AV_CSV_TOKEN);
}

/* Fill backwards, padding only file numbers. */
static char *digits(char *end, uint32_t n, unsigned width)
{
    char *p = end;
    do {
        *--p = (char)('0' + n % 10);
        n /= 10;
    } while (n || (unsigned)(end - p) < width);
    return p;
}

bool av_csv_uint(av_csv_writer *w, uint32_t n)
{
    char buf[10];
    char *p = digits(buf + sizeof buf, n, 1);
    return field(w, p, buf + sizeof buf - p);
}

bool av_csv_finish(av_csv_writer *w, uint16_t expected, size_t *bytes)
{
    if (bytes) *bytes = 0;
    if (!w || w->error) return false;
    if (!bytes || !w->buf) return fail(w, AV_CSV_ARG);
    if (!expected || expected != w->fields || !w->used) return fail(w, AV_CSV_FIELDS);
    if (w->cap - w->used < 2) return fail(w, AV_CSV_SPACE);
    w->buf[w->used++] = '\n';
    w->buf[w->used] = '\0';
    *bytes = w->used;
    w->buf = NULL;
    return true;
}

static av_csv_status header_length(const char *s, uint8_t fields, size_t *bytes)
{
    unsigned count = 1;
    bool empty = true;
    for (size_t i = 0; i < AV_CSV_LINE_MAX; ++i) {
        char c = s[i];
        if (c == '\n') {
            if (s[i + 1]) return AV_CSV_TOKEN;
            if (empty || count != fields) return AV_CSV_FIELDS;
            *bytes = i + 1;
            return AV_CSV_OK;
        }
        if (c == ',') {
            if (empty) return AV_CSV_FIELDS;
            ++count;
            empty = true;
        } else {
            if (!token_char(c)) return AV_CSV_TOKEN;
            empty = false;
        }
    }
    return AV_CSV_RANGE;
}

/* Copy the directory and stem once. Return the end of the six-digit slot. */
static av_csv_status path_prefix(const av_csv_job *job, char *path, size_t cap,
                                 char **end)
{
    const char *s = job->directory;
    if (*s != '/' || !*job->stem) return AV_CSV_ARG;
    size_t n = 0;
    bool stem = false;
    for (;;) {
        /* Reserve the suffix and its NUL before copying each prefix byte. */
        if (n + sizeof("-000000.csv") > AV_CSV_PATH_MAX) return AV_CSV_RANGE;
        if (n + sizeof("-000000.csv") >= cap) return AV_CSV_SPACE;
        char c = *s++;
        if (c == '/') {
            if (stem || (n && (path[n - 1] == '/' || path[n - 1] == '.')))
                return AV_CSV_ARG;
        } else if (!name_char(c)) return AV_CSV_ARG;
        path[n++] = c;
        if (*s) continue;
        if (c == '.' || (c == '/' && n > 1)) return AV_CSV_ARG;
        if (stem) break;
        if (n > 1) path[n++] = '/';
        stem = true;
        s = job->stem;
    }
    path[n] = '-';
    *end = path + n + sizeof("-000000") - 1;
    memcpy(*end, ".csv", sizeof(".csv"));
    return AV_CSV_OK;
}

static av_csv_status fs_error(av_csv_result *out, av_csv_status status, uint8_t rc)
{
    out->fs_valid = true;
    out->fs_code = rc;
    return status;
}

static av_csv_status choose(const char *path, char *end, av_csv_result *out)
{
    unsigned lo = 0, hi = 1000000, probe = 1;
    do {
        digits(end, probe, 6);
        uint8_t rc = csv_stat(path, NULL, NULL);
        if (rc == CSV_MISSING) hi = probe;
        else if (rc == CSV_OK) lo = probe;
        else return fs_error(out, AV_CSV_STAT, rc);
        probe = lo + (hi - lo) / 2;
    } while (hi - lo > 1);
    if (hi == 1000000) return AV_CSV_NUMBER_LIMIT;
    digits(end, hi, 6);
    out->file_number = hi;
    return AV_CSV_OK;
}

av_csv_status av_csv_save_new(const av_csv_job *job, char *path, size_t path_cap,
                              char *work, size_t capacity, av_csv_result *out)
{
    if (!out) return AV_CSV_ARG;
    *out = (av_csv_result){0};
    if (!job || !path || !work || !job->directory || !job->stem ||
        !job->header || !job->fields || !job->row_count || !job->emit)
        return AV_CSV_ARG;
    /* Even an all-empty row needs separators, LF and NUL. No blank lines. */
    if (capacity < 3 || capacity <= job->fields) return AV_CSV_SPACE;
    size_t bytes;
    av_csv_status status = header_length(job->header, job->fields, &bytes);
    if (status) return status;
    char *end;
    status = path_prefix(job, path, path_cap, &end);
    if (status) return status;
    status = choose(path, end, out);
    if (status) return status;

    csv_file file = {0};
    uint8_t rc = csv_create(&file, path);
    if (rc != CSV_OK)
        return fs_error(out, rc == CSV_EXISTS ? AV_CSV_COLLISION : AV_CSV_CREATE, rc);
    out->created = true;
    uint32_t expected = 0;
    /* Row zero is the header. Advance only after a confirmed full transfer. */
    const char *data = job->header;
    for (;;) {
        size_t actual;
        expected += bytes;
        rc = csv_write(&file, data, bytes, &actual);
        out->written_bytes += actual;
        if (rc != CSV_OK || actual != bytes) {
            status = fs_error(out, rc != CSV_OK ? AV_CSV_WRITE : AV_CSV_SHORT_WRITE, rc);
            break;
        }
        out->rows_written = out->failed_row;
        if (out->rows_written == job->row_count) {
            out->failed_row = 0;
            break;
        }
        ++out->failed_row;
        av_csv_writer w;
        av_csv_begin(&w, work, capacity);
        if (!job->emit(&w, job->ctx, out->failed_row) ||
            !av_csv_finish(&w, job->fields, &bytes)) {
            status = w.error ? w.error : AV_CSV_EMIT;
            break;
        }
        data = work;
    }
    out->close_attempted = true;
    out->close_code = csv_close(&file);
    if (status) return status;
    if (out->close_code != CSV_OK) return fs_error(out, AV_CSV_CLOSE, out->close_code);
    bool matches;
    rc = csv_stat(path, &expected, &matches);
    if (rc != CSV_OK || !matches) return fs_error(out, AV_CSV_VERIFY, rc);
    return AV_CSV_OK;
}
