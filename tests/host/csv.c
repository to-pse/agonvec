/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/csv.h>
#include <rt_fatfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static void writer(void)
{
    av_csv_writer w;
    char buf[4098], large[4096];
    size_t n;
    const char expected[] = ",0,,16777215,16777216,2147483648,4294967295,Az09._:+/@=;-,\n";
    memset(buf, '!', sizeof buf);
    CHECK(av_csv_begin(&w, buf + 1, sizeof expected));
    CHECK(av_csv_empty(&w) && av_csv_uint(&w, 0) && av_csv_empty(&w));
    CHECK(av_csv_uint(&w, 16777215) && av_csv_uint(&w, 16777216));
    CHECK(av_csv_uint(&w, 2147483648U) && av_csv_uint(&w, UINT32_MAX));
    CHECK(av_csv_token(&w, "Az09._:+/@=;-", 13) && av_csv_empty(&w));
    CHECK(av_csv_finish(&w, 9, &n) && n == sizeof expected - 1);
    CHECK(!memcmp(buf + 1, expected, sizeof expected));
    CHECK(buf[0] == '!' && buf[sizeof expected + 1] == '!');
    CHECK(!av_csv_empty(&w) && w.error == AV_CSV_ARG);

    CHECK(!av_csv_begin(NULL, buf, 5));
    CHECK(!av_csv_begin(&w, NULL, 5) && w.error == AV_CSV_ARG);
    CHECK(!av_csv_begin(&w, buf, 1) && w.error == AV_CSV_SPACE);
    CHECK(av_csv_begin(&w, buf, 3) && av_csv_empty(&w) && av_csv_empty(&w));
    CHECK(av_csv_finish(&w, 2, &n) && n == 2 && !strcmp(buf, ",\n"));
    CHECK(av_csv_begin(&w, buf, 11) && !av_csv_uint(&w, UINT32_MAX));
    CHECK(!av_csv_empty(&w) && !av_csv_finish(&w, 0, &n) && !n && w.error == AV_CSV_SPACE);
    CHECK(av_csv_begin(&w, buf, 12) && av_csv_uint(&w, UINT32_MAX));
    CHECK(!av_csv_finish(&w, 2, &n) && w.error == AV_CSV_FIELDS);
    CHECK(av_csv_begin(&w, buf, 12) && av_csv_uint(&w, 0) && av_csv_empty(&w));
    CHECK(!av_csv_finish(&w, 1, &n) && w.error == AV_CSV_FIELDS);
    CHECK(av_csv_begin(&w, buf, 12) && !av_csv_token(&w, NULL, 10) && w.error == AV_CSV_ARG);
    const char *bad[] = {"", " ", "a,b", "a\"b", "\r", "\n", "\t", "\177", "\200", "x%y", "abcd"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        CHECK(av_csv_begin(&w, buf, 12) && av_csv_uint(&w, 1));
        CHECK(!av_csv_token(&w, bad[i], 3) && w.error == AV_CSV_TOKEN);
        CHECK(!av_csv_uint(&w, 2) && !av_csv_finish(&w, 1, &n) && !n && w.error == AV_CSV_TOKEN);
    }
    memset(large, 'x', sizeof large);
    large[4094] = 0;
    CHECK(av_csv_begin(&w, buf, sizeof buf) && av_csv_token(&w, large, 4094));
    CHECK(av_csv_finish(&w, 1, &n) && n == 4095 && buf[4094] == '\n' && !buf[4095]);
    large[4094] = 'x';
    large[4095] = 0;
    CHECK(av_csv_begin(&w, buf, sizeof buf) && !av_csv_token(&w, large, 4095));
    CHECK(w.error == AV_CSV_RANGE);
}

/* Sparse prefix for large directories, byte images for actual creations. */
typedef struct {
    char path[128], data[8192];
    size_t size;
} image;
static image disk[12];
static unsigned files, occupied, hole;
static FIL *opened;
static struct {
    unsigned stat_at, write_at;
    uint8_t stat, create, write, close, verify;
    size_t actual;
    bool wrong_size, directory;
} fault;
static struct {
    unsigned probes, writes, emits, count;
    char events[550], free_path[128];
} trace;

static void event(char c)
{
    CHECK(trace.count + 1 < sizeof trace.events);
    trace.events[trace.count++] = c;
}

static image *find(const char *path)
{
    for (unsigned i = 0; i < files; ++i)
        if (!strcmp(path, disk[i].path)) return &disk[i];
    return NULL;
}

static image *add(const char *path, const char *text)
{
    CHECK(!find(path) && files < sizeof disk / sizeof *disk);
    image *f = &disk[files++];
    strcpy(f->path, path);
    strcpy(f->data, text);
    f->size = strlen(text);
    return f;
}

static unsigned number(const char *path)
{
    const char *p = strrchr(path, '-');
    CHECK(p && strlen(++p) == 10 && !strcmp(p + 6, ".csv"));
    CHECK(strspn(p, "0123456789") == 6 && atoi(p) > 0);
    return (unsigned)atoi(p);
}

uint8_t ffs_stat(FILINFO *info, const char *path)
{
    CHECK(!opened);
    image *f = find(path);
    if (trace.count && trace.events[trace.count - 1] == 'C') {
        event('V');
        CHECK(!fault.close && f == &disk[files - 1]);
        info->fattrib = fault.directory ? AM_DIR : 0;
        info->fsize = f->size + fault.wrong_size;
        return fault.verify;
    }
    event('S');
    CHECK(++trace.probes <= 21);
    unsigned n = number(path);
    if (trace.probes == 1) CHECK(n == 1);
    if (trace.probes == fault.stat_at) return fault.stat;
    if (f || (n <= occupied && n != hole)) {
        info->fsize = f ? f->size : 0;
        info->fattrib = f ? 0 : AM_DIR;
        return FR_OK;
    }
    strcpy(trace.free_path, path);
    return FR_NO_FILE;
}

uint8_t ffs_fopen(FIL *file, const char *path, uint8_t mode)
{
    event('N');
    CHECK(!opened && mode == (FA_WRITE | FA_CREATE_NEW));
    CHECK(!strcmp(path, trace.free_path) && !find(path));
    CHECK(number(path) > occupied || number(path) == hole);
    if (fault.create == FR_EXIST) add(path, "other");
    if (fault.create) return fault.create;
    opened = file;
    file->id = files;
    add(path, "");
    return FR_OK;
}

uint8_t rt_ffs_write(FIL *file, const char *s, size_t n, size_t *actual)
{
    event('W');
    CHECK(opened == file && n && n <= 4095 && s[n - 1] == '\n');
    CHECK(!memchr(s, '\n', n - 1) && !memchr(s, 0, n));
    image *f = &disk[file->id];
    bool inject = ++trace.writes == fault.write_at;
    *actual = inject ? fault.actual : n;
    CHECK(*actual <= n && f->size + *actual <= sizeof f->data);
    memcpy(f->data + f->size, s, *actual);
    f->size += *actual;
    return inject ? fault.write : FR_OK;
}

uint8_t ffs_fclose(FIL *file)
{
    event('C');
    CHECK(opened == file);
    opened = NULL;
    return fault.close;
}

static bool emit(av_csv_writer *w, const void *ctx, uint8_t index)
{
    event('E');
    CHECK(index == ++trace.emits && opened);
    if (ctx && index == 2) {
        switch (*(const char *)ctx) {
        case 'e': return false;
        case 't': av_csv_token(w, "bad,", 4); return true;
        case 'f': return av_csv_uint(w, 1);
        }
    }
    return av_csv_uint(w, index) && av_csv_empty(w) && av_csv_uint(w, UINT32_MAX);
}

#define HEADER "index,optional,value\n"
#define ROW "1,,4294967295\n"
static av_csv_job job;
static av_csv_result r;
static char path[129], work[4096];

static void reset(void)
{
    CHECK(!opened);
    memset(&fault, 0, sizeof fault);
    files = occupied = hole = 0;
    job = (av_csv_job){"/", "demo-session-v1", HEADER, 3, 1, emit, NULL};
}

static av_csv_status save(size_t cap, size_t size)
{
    memset(&trace, 0, sizeof trace);
    memset(&r, 0xff, sizeof r);
    av_csv_status status = av_csv_save_new(&job, path, cap, work, size, &r);
    CHECK(!opened && r.created == r.close_attempted);
    CHECK((strchr(trace.events, 'C') != NULL) == r.created);
    CHECK((strchr(trace.events, 'V') != NULL) == (status == AV_CSV_OK || status == AV_CSV_VERIFY));
    if (r.created) CHECK(r.written_bytes == find(path)->size && r.close_code == fault.close);
    if (status == AV_CSV_OK) CHECK(r.created && r.rows_written == job.row_count &&
                                  !r.failed_row && trace.writes == 1u + job.row_count);
    return status;
}

static av_csv_status run(void)
{
    return save(sizeof path, sizeof work);
}

static void reports(void)
{
    const unsigned counts[] = {1, 2, 16, 85, 255};
    for (unsigned i = 0; i < sizeof counts / sizeof *counts; ++i) {
        reset();
        job.row_count = counts[i];
        CHECK(run() == AV_CSV_OK && trace.probes == 1);
        char expected[8192] = HEADER;
        for (unsigned j = 1; j <= counts[i]; ++j)
            sprintf(expected + strlen(expected), "%u,,4294967295\n", j);
        CHECK(r.written_bytes == strlen(expected) && !memcmp(disk[0].data, expected, strlen(expected)));
    }
    reset();
    CHECK(save(sizeof "/demo-session-v1-000001.csv", sizeof ROW) == AV_CSV_OK);
    CHECK(!strcmp(trace.events, "SNWEWCV"));
    CHECK(save(strlen(path), sizeof ROW) == AV_CSV_SPACE && !trace.count);
    CHECK(save(128, 1) == AV_CSV_SPACE && !trace.count);
    CHECK(save(128, 3) == AV_CSV_SPACE && !trace.count);
    char stem[117];
    memset(stem, 'a', sizeof stem);
    stem[115] = 0;
    job.stem = stem;
    CHECK(save(128, sizeof work) == AV_CSV_OK && strlen(path) == 127);
    stem[115] = 'a';
    stem[116] = 0;
    CHECK(run() == AV_CSV_RANGE && !trace.count);
    reset();
    const char *bad[] = {"", "rel", "/a/", "/../abc", "/a//b", "/a.", "/a/.", "/@a", "/a b"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; ++i) {
        job.directory = bad[i];
        CHECK(run() == AV_CSV_ARG && !trace.count && !r.created && !r.file_number);
    }
    job.directory = "/";
    job.stem = "a/b";
    CHECK(run() == AV_CSV_ARG && !trace.count);
    reset();
    job.header = "a,b\n";
    CHECK(run() == AV_CSV_FIELDS && !trace.count);
    job.header = "a,,c\n";
    CHECK(run() == AV_CSV_FIELDS && !trace.count);
    job.header = "a,b,c\r\n";
    CHECK(run() == AV_CSV_TOKEN && !trace.count);
    job.header = "a,b,c";
    CHECK(run() == AV_CSV_TOKEN && !trace.count);
    job.header = "a,b,c\nx\n";
    CHECK(run() == AV_CSV_TOKEN && !trace.count);
    char header[4097] = "a,b,";
    memset(header + 4, 'x', 4090);
    strcpy(header + 4094, "\n");
    job.header = header;
    CHECK(save(128, sizeof ROW) == AV_CSV_OK && r.written_bytes == 4095 + strlen(ROW));
    strcpy(header + 4094, "x\n");
    CHECK(run() == AV_CSV_RANGE && !trace.count);
    reset();
    job.row_count = 0;
    CHECK(run() == AV_CSV_ARG && !trace.count);
    CHECK(av_csv_save_new(NULL, path, 128, work, 10, &r) == AV_CSV_ARG && !r.created);
    CHECK(av_csv_save_new(&job, path, 128, work, 10, NULL) == AV_CSV_ARG);
}

static void numbering(void)
{
    const unsigned prefixes[] = {0, 1, 9, 99, 999, 9999, 99999, 500000, 998765, 999998};
    for (unsigned i = 0; i < sizeof prefixes / sizeof *prefixes; ++i) {
        reset();
        occupied = prefixes[i];
        CHECK(run() == AV_CSV_OK && r.file_number == occupied + 1 && number(path) == r.file_number);
    }
    reset();
    occupied = 999999;
    CHECK(run() == AV_CSV_NUMBER_LIMIT && trace.probes == 21 && !r.file_number && !r.created);
    hole = 500000;
    CHECK(run() == AV_CSV_OK && r.file_number == hole);
    hole = 1;
    CHECK(run() == AV_CSV_OK && r.file_number == 1 && trace.probes == 1);
    reset();
    add("/demo-session-v1-000001.csv", "");
    add("/demo-session-v1-000002.csv", "old,");
    CHECK(run() == AV_CSV_OK && r.file_number == 3);
    job.stem = "demo-bench-v2";
    CHECK(run() == AV_CSV_OK && r.file_number == 1);
    job.stem = "demo-session-v2";
    CHECK(run() == AV_CSV_OK && r.file_number == 1);
    job.stem = "demo-session-v1";
    job.directory = "/data/set.1";
    CHECK(run() == AV_CSV_OK && !strcmp(path, "/data/set.1/demo-session-v1-000001.csv"));
    CHECK(run() == AV_CSV_OK && r.file_number == 2);
    job.directory = "/";
    CHECK(run() == AV_CSV_OK && r.file_number == 4);
    CHECK(!disk[0].size && disk[1].size == 4 && !memcmp(disk[1].data, "old,", 4));
}

static void failures(void)
{
    reset();
    fault.stat_at = 1;
    fault.stat = FR_NO_PATH;
    CHECK(run() == AV_CSV_STAT && !strcmp(trace.events, "S") && r.fs_valid && r.fs_code == 5);
    occupied = 9;
    fault.stat_at = 3;
    fault.stat = 244;
    CHECK(run() == AV_CSV_STAT && !strcmp(trace.events, "SSS") && !r.file_number && r.fs_code == 244);
    reset();
    fault.create = 10;
    CHECK(run() == AV_CSV_CREATE && !strcmp(trace.events, "SN") && r.fs_valid && r.fs_code == 10);
    fault.create = FR_EXIST;
    CHECK(run() == AV_CSV_COLLISION && !strcmp(trace.events, "SN") && r.file_number == 1);
    CHECK(!r.created && r.fs_code == FR_EXIST && !strcmp(disk[0].data, "other"));
    fault.create = 0;
    CHECK(run() == AV_CSV_OK && r.file_number == 2 && !memcmp(disk[0].data, "other", 5));

    for (unsigned i = 0; i < 4; ++i) {
        reset();
        job.row_count = 16;
        fault.write_at = i ? 3 : 1;
        fault.actual = i == 1 ? 0 : 4;
        fault.write = i >= 2 ? FR_DISK_ERR : FR_OK;
        fault.close = i == 3 ? 9 : 0;
        CHECK(run() == (fault.write ? AV_CSV_WRITE : AV_CSV_SHORT_WRITE));
        CHECK(!strcmp(trace.events, i ? "SNWEWEWC" : "SNWC"));
        CHECK(r.fs_valid && r.fs_code == fault.write && r.failed_row == (i ? 2 : 0));
        CHECK(r.rows_written == (i ? 1 : 0) && r.written_bytes == (i ? strlen(HEADER ROW) : 0) + fault.actual);
        image old = disk[0];
        memset(&fault, 0, sizeof fault);
        CHECK(run() == AV_CSV_OK && r.file_number == 2 && !memcmp(&old, disk, sizeof old));
    }
    reset();
    fault.write_at = 2;
    fault.actual = strlen(ROW);
    fault.write = FR_DISK_ERR;
    CHECK(run() == AV_CSV_WRITE && !r.rows_written && r.written_bytes == strlen(HEADER ROW));
    reset();
    CHECK(save(128, strlen(ROW)) == AV_CSV_SPACE && !strcmp(trace.events, "SNWEC"));
    CHECK(r.failed_row == 1 && !r.fs_valid && r.written_bytes == strlen(HEADER));
    const av_csv_status errors[] = {AV_CSV_EMIT, AV_CSV_TOKEN, AV_CSV_FIELDS};
    for (unsigned i = 0; i < 3; ++i) {
        reset();
        job.ctx = &"etf"[i];
        job.row_count = 85;
        fault.close = 7;
        CHECK(run() == errors[i] && !strcmp(trace.events, "SNWEWEC") && !r.fs_valid);
        CHECK(r.failed_row == 2 && r.rows_written == 1 && r.written_bytes == strlen(HEADER ROW));
    }
    reset();
    fault.close = FR_DISK_ERR;
    CHECK(run() == AV_CSV_CLOSE && !strcmp(trace.events, "SNWEWC") && !r.failed_row);
    CHECK(r.fs_valid && r.fs_code == FR_DISK_ERR && r.rows_written == 1);
    for (unsigned i = 0; i < 3; ++i) {
        reset();
        fault.verify = i == 0 ? FR_NO_FILE : FR_OK;
        fault.wrong_size = i == 1;
        fault.directory = i == 2;
        CHECK(run() == AV_CSV_VERIFY && !strcmp(trace.events, "SNWEWCV"));
        CHECK(r.fs_valid && r.fs_code == fault.verify && !r.failed_row && r.rows_written == 1);
    }
}

int main(void)
{
    writer();
    reports();
    numbering();
    failures();
    puts("csv: OK");
    return 0;
}
