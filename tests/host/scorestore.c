/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/scorestore.h>
#include <agon/mos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

#define HEADER "AGONVEC-HIGHSCORES-1\nAGONZONE\n"
#define NEW HEADER "2\nNEW,4294967295\nAAA,1\nEND\n"
#define OLD "AGONZONE-HIGHSCORES-1\nOLD,10\nEND\n"
#define BAK HEADER "1\nBAK,20\nEND\n"
#define TMP HEADER "1\nTMP,30\nEND\n"
#define OIDS "AGONOIDS-HIGHSCORES-1\nO  ,40\n"
enum { P, B, T, FILES };
static const char *const paths[] = {"/p", "/b", "/t"};
static char work[190];
static const av_scorestore store = {"AGONZONE", "/p", "/b", "/t", work + 1, 188};

typedef struct {
    bool present;
    size_t length;
    char data[AV_SCORECODEC_BUFFER_SIZE(255) + 1];
} image;
static image disk[FILES], snapshot[FILES];
static FIL *opened;
static unsigned changes, opens, reads;
static bool staged;

/* P/B/T = open that path, r = read, e = EOF, s = status, c = close. */
static const char *expected_ops;

static void observe(char op)
{
    if (expected_ops) {
        CHECK(*expected_ops == op);
        ++expected_ops;
    }
}

enum fault {
    NONE, OPEN, SHORT_READ, EXCESS_COUNT, READ_ERROR, READ_CLOSE, WRITE_OPEN, ZERO_WRITE, SHORT_WRITE,
    WRITE_ERROR, WRITE_CLOSE, REOPEN, SHORT_VERIFY, VERIFY_ERROR, VERIFY_CLOSE,
    CHANGED, EXTRA, REMOVE_B, REMOVE_P, MOVE_T_B, MOVE_P_B, INSTALL, RESTORE
};
static enum fault fault;
static unsigned target;
static bool triggered;

static bool fail(enum fault f)
{
    if (fault != f) return false;
    triggered = true;
    return true;
}

static unsigned index_of(const char *path)
{
    for (unsigned i = 0; i < FILES; ++i)
        if (!strcmp(path, paths[i])) return i;
    CHECK(false);
    return 0;
}

static void put(unsigned id, const char *text)
{
    image *d = disk + id;
    d->present = text != NULL;
    d->length = text ? strlen(text) : 0;
    CHECK(d->length <= sizeof d->data);
    if (text) memcpy(d->data, text, d->length);
}

static bool matches(unsigned id, const char *text)
{
    image *d = disk + id;
    return text ? d->present && d->length == strlen(text) && !memcmp(d->data, text, d->length)
                : !d->present;
}

static void reset(const char *primary, const char *backup, const char *temporary)
{
    CHECK(!opened);
    put(P, primary);
    put(B, backup);
    put(T, temporary);
    work[0] = work[189] = '!';
    fault = NONE;
    target = P;
    triggered = staged = false;
    changes = opens = reads = 0;
}

uint8_t ffs_fopen(FIL *f, const char *path, uint8_t mode)
{
    unsigned id = index_of(path);
    CHECK(!opened);
    if (expected_ops) CHECK(mode == FA_READ);
    observe("PBT"[id]);
    ++opens;
    if (mode == FA_READ) {
        if (staged && fail(REOPEN)) return FR_DISK_ERR;
        if (id == target && fail(OPEN)) return FR_NO_PATH;
        if (!disk[id].present) return FR_NO_FILE;
    } else {
        CHECK(id == T && mode == (FA_CREATE_ALWAYS | FA_WRITE));
        if (fail(WRITE_OPEN)) return FR_DISK_ERR;
        ++changes;
        put(id, "");
        staged = true;
    }
    *f = (FIL){0, id, mode};
    opened = f;
    return FR_OK;
}

size_t ffs_fread(FIL *f, char *out, size_t n)
{
    CHECK(opened == f && f->mode == FA_READ);
    if (expected_ops) CHECK(n == store.size);
    observe('r');
    ++reads;
    if (!staged && f->id == target && fail(EXCESS_COUNT)) return n + 1;
    image *d = disk + f->id;
    if (n > d->length - f->pos) n = d->length - f->pos;
    if (n && ((!staged && f->id == target && fail(SHORT_READ)) ||
              (staged && f->pos && fail(SHORT_VERIFY)))) --n;
    memcpy(out, d->data + f->pos, n);
    f->pos += n;
    return n;
}

size_t ffs_fwrite(FIL *f, const char *data, size_t n)
{
    CHECK(opened == f && f->id == T && f->mode != FA_READ && !f->pos && n);
    CHECK(n < sizeof disk[T].data);
    if (fail(ZERO_WRITE)) n = 0;
    if (fail(SHORT_WRITE)) --n;
    memcpy(disk[T].data, data, n);
    disk[T].length = f->pos = n;
    /* A different but still valid table must not pass verification. */
    if (fail(CHANGED)) disk[T].data[n - 6] = '2';
    if (fail(EXTRA)) disk[T].data[disk[T].length++] = '!';
    return n;
}

uint8_t ffs_feof(FIL *f)
{
    CHECK(opened == f && f->mode == FA_READ);
    observe('e');
    return f->pos == disk[f->id].length;
}

uint8_t ffs_ferror(FIL *f)
{
    CHECK(opened == f);
    observe('s');
    if (staged ? fail(f->mode == FA_READ ? VERIFY_ERROR : WRITE_ERROR)
               : f->id == target && fail(READ_ERROR)) return FR_DISK_ERR;
    return FR_OK;
}

uint8_t ffs_fclose(FIL *f)
{
    CHECK(opened == f);
    observe('c');
    opened = NULL;
    if (staged ? fail(f->mode == FA_READ ? VERIFY_CLOSE : WRITE_CLOSE)
               : f->id == target && fail(READ_CLOSE)) return FR_DISK_ERR;
    return FR_OK;
}

uint8_t ffs_unlink(const char *path)
{
    unsigned id = index_of(path);
    CHECK(!opened && id != T && disk[id].present);
    if (fail(id == P ? REMOVE_P : REMOVE_B)) return FR_DISK_ERR;
    ++changes;
    put(id, NULL);
    return FR_OK;
}

uint8_t ffs_rename(const char *from, const char *to)
{
    unsigned a = index_of(from), b = index_of(to);
    CHECK(!opened && a != b && b != T && disk[a].present);
    if (disk[b].present) return FR_EXIST;
    if (b == B && fail(a == P ? MOVE_P_B : MOVE_T_B)) return FR_DISK_ERR;
    if (a == T && b == P && (fail(INSTALL) || fault == RESTORE)) return FR_DISK_ERR;
    if (a == B && fail(RESTORE)) return FR_DISK_ERR;
    ++changes;
    disk[b] = disk[a];
    put(a, NULL);
    return FR_OK;
}

/* Every load must be read-only, even following an interrupted rotation. */
static void load_once(av_scorestore_result expected, uint32_t first, bool extended, bool *io)
{
    av_score_entry rows[10], before[10];
    av_scores t;
    memset(rows, 0x55, sizeof rows);
    CHECK(av_scores_init(&t, rows, 10) && av_scores_insert(&t, 99, "RAM") == 0);
    memcpy(before, rows, sizeof rows);
    memcpy(snapshot, disk, sizeof disk);
    unsigned old = changes;
    av_score_format format = AV_SCORE_FORMAT_AGONOIDS;
    av_scorestore_result result = extended ? av_scorestore_load_ex(&store, &t, &format, io)
                                          : av_scorestore_load(&store, &t, &format);
    CHECK(result == expected);
    CHECK(!opened && changes == old && !memcmp(disk, snapshot, sizeof disk));
    CHECK(t.entries == rows && t.capacity == 10 && work[0] == '!' && work[189] == '!');
    if (first) {
        CHECK(t.count && rows[0].score == first && av_scores_valid(&t));
        CHECK(format == (first == 10 ? AV_SCORE_FORMAT_AGONZONE : AV_SCORE_FORMAT_AGONVEC));
    } else {
        CHECK(format == AV_SCORE_FORMAT_AGONOIDS && t.count == 1);
        CHECK(!memcmp(before, rows, sizeof rows));
    }
}

static void load(av_scorestore_result expected, uint32_t first)
{
    load_once(expected, first, false, NULL);
}

/* Each entry point must independently match the same operation sequence. */
static void traced_load(const char *ops, av_scorestore_result result, uint32_t first, bool io)
{
    bool error = !io;
    expected_ops = ops;
    load(result, first);
    CHECK(!*expected_ops);
    expected_ops = ops;
    load_once(result, first, true, NULL);
    CHECK(!*expected_ops);
    expected_ops = ops;
    load_once(result, first, true, &error);
    CHECK(!*expected_ops && error == io);
    expected_ops = NULL;
}

static void load_errors(void)
{
    reset(OLD, BAK, TMP);
    fault = OPEN;
    target = B;  /* Not visited after a successful primary. */
    traced_load("Presc", AV_SCORESTORE_PRIMARY, 10, false);
    CHECK(!triggered);
    reset(NULL, BAK, TMP);
    traced_load("PBresc", AV_SCORESTORE_BACKUP, 20, false);
    reset("bad", BAK, TMP);
    traced_load("PrescBresc", AV_SCORESTORE_BACKUP, 20, false);
    reset(OIDS, NULL, TMP);
    traced_load("PrescBTresc", AV_SCORESTORE_TEMPORARY, 30, false);
    reset(HEADER "11\nEND\n", NULL, NULL);
    traced_load("PrescBT", AV_SCORESTORE_INVALID, 0, false);
    reset(NULL, NULL, NULL);
    traced_load("PBT", AV_SCORESTORE_MISSING, 0, false);

    for (enum fault f = OPEN; f <= READ_CLOSE; ++f) {
        reset(OLD, BAK, TMP);
        fault = f;
        traced_load(f == OPEN ? "PBresc" : "PrescBresc", AV_SCORESTORE_BACKUP, 20, true);
        put(B, "bad");
        traced_load(f == OPEN ? "PBrescTresc" : "PrescBrescTresc",
                    AV_SCORESTORE_TEMPORARY, 30, true);
        put(P, NULL);
        target = B;
        traced_load(f == OPEN ? "PBTresc" : "PBrescTresc", AV_SCORESTORE_TEMPORARY, 30, true);
        put(T, "bad");
        traced_load(f == OPEN ? "PBTresc" : "PBrescTresc", AV_SCORESTORE_IO_ERROR, 0, true);
    }

    reset(OLD, BAK, TMP);
    bool error = false;
    fault = READ_CLOSE;
    load_once(AV_SCORESTORE_BACKUP, 20, true, &error);
    CHECK(error);
    fault = NONE;
    load_once(AV_SCORESTORE_PRIMARY, 10, true, &error);
    CHECK(!error);
}

static void save(av_scorestore_result expected)
{
    av_score_entry rows[10] = {{UINT32_MAX, "NEW"}, {1, "AAA"}}, before[10];
    av_scores t = {rows, 10, 2};
    memcpy(before, rows, sizeof rows);
    CHECK(av_scorestore_save(&store, &t) == expected);
    CHECK(t.entries == rows && t.count == 2 && t.capacity == 10 && !memcmp(before, rows, sizeof rows));
    CHECK(!opened && work[0] == '!' && work[189] == '!');
    if (fault != NONE) CHECK(triggered);
    staged = false;
    fault = NONE;
}

static void combinations(void)
{
    const char *p[] = {NULL, "bad", OLD}, *b[] = {NULL, "", BAK}, *t[] = {NULL, "bad", TMP};
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
            for (unsigned k = 0; k < 3; ++k) {
                reset(p[i], b[j], t[k]);
                if (i == 2) load(AV_SCORESTORE_PRIMARY, 10);
                else if (j == 2) load(AV_SCORESTORE_BACKUP, 20);
                else if (k == 2) load(AV_SCORESTORE_TEMPORARY, 30);
                else load(i || j || k ? AV_SCORESTORE_INVALID : AV_SCORESTORE_MISSING, 0);
                CHECK(opens == (i == 2 ? 1u : j == 2 ? 2u : 3u));
                save(AV_SCORESTORE_OK);
                CHECK(matches(P, NEW) && matches(T, NULL));
                CHECK(matches(B, i == 2 ? OLD : j == 2 ? BAK : k == 2 ? TMP : b[j]));
                load(AV_SCORESTORE_PRIMARY, UINT32_MAX);
            }
    reset(OIDS, NULL, NULL);
    load(AV_SCORESTORE_INVALID, 0);
    save(AV_SCORESTORE_CONFLICT);
    CHECK(!changes && matches(P, OIDS));
    av_scorestore other = store;
    char second[188];
    other.game = "AGONOIDS";
    other.buffer = second;
    av_score_entry rows[10];
    av_scores table;
    av_score_format format;
    CHECK(av_scores_init(&table, rows, 10));
    CHECK(av_scorestore_load(&other, &table, &format) == AV_SCORESTORE_PRIMARY);
    CHECK(format == AV_SCORE_FORMAT_AGONOIDS && rows[0].score == 40);
    CHECK(av_scorestore_save(&other, &table) == AV_SCORESTORE_OK && matches(B, OIDS));
    CHECK(matches(P, "AGONVEC-HIGHSCORES-1\nAGONOIDS\n1\nO  ,40\nEND\n"));
    reset(OLD, BAK, HEADER "11\nEND\n");
    save(AV_SCORESTORE_CONFLICT);
    CHECK(!changes && matches(P, OLD) && matches(B, BAK));
    load(AV_SCORESTORE_PRIMARY, 10);
    reset(HEADER "0\nEND\n", NULL, NULL);
    CHECK(av_scorestore_load(&store, &table, NULL) == AV_SCORESTORE_PRIMARY && !table.count);
    CHECK(av_scorestore_save(&store, &table) == AV_SCORESTORE_OK && matches(P, HEADER "0\nEND\n"));
}

/* Synthetic counterparts of the two full files and one short file. */
#define OIDS_TOP(eol, third) "AGONOIDS-HIGHSCORES-1" eol \
    "AX0,10000" eol "BX1,9000" eol third eol "DX3,7000" eol "EX4,6000" eol \
    "FX5,5000" eol "GX6,4000" eol "HX7,3000" eol "IX8,2000" eol "JX9,1000" eol
#define OIDS_SHORT(eol) "AGONOIDS-HIGHSCORES-1" eol "BAK,1200" eol

static void agonoids(void)
{
    static const char primary[] = OIDS_TOP("\r\n", "CX2,8000");
    static const char backup[] = OIDS_TOP("\r\n", "OLD,7500");
    static const char single[] = OIDS_SHORT("\r\n");
    static const char *const files[] = {
        primary, backup, single, OIDS_TOP("\n", "CX2,8000"), OIDS_TOP("\n", "OLD,7500"), OIDS_SHORT("\n")
    };
    static const char next[] = "AGONVEC-HIGHSCORES-1\nAGONOIDS\n10\n"
        "AX0,10000\nBX1,9000\nNEW,8500\nCX2,8000\nDX3,7000\nEX4,6000\n"
        "FX5,5000\nGX6,4000\nHX7,3000\nIX8,2000\nEND\n";
    static const char last[] = "AGONVEC-HIGHSCORES-1\nAGONOIDS\n10\n"
        "AX0,10000\nBX1,9000\nNEW,8500\nTIE,8500\nCX2,8000\nDX3,7000\nEX4,6000\n"
        "FX5,5000\nGX6,4000\nHX7,3000\nEND\n";
    av_scorestore s = store;
    s.game = "AGONOIDS";
    av_score_entry rows[10];
    av_scores t;
    av_score_format kind;
    CHECK(av_scores_init(&t, rows, 10));
    for (unsigned i = 0; i < sizeof files / sizeof files[0]; ++i) {
        for (unsigned j = P; j < FILES; ++j) {
            reset(NULL, NULL, NULL);
            put(j, files[i]);
            CHECK(av_scorestore_load(&s, &t, &kind) == AV_SCORESTORE_PRIMARY + j);
            CHECK(kind == AV_SCORE_FORMAT_AGONOIDS && !changes && matches(j, files[i]));
            if (i % 3 == 2) CHECK(t.count == 1 && rows[0].score == 1200);
            else CHECK(t.count == 10 && rows[2].score == (i % 3 ? 7500u : 8000u));
        }
    }

    /* Misclassifying both as invalid used to allow replacement without
     * protecting the primary. Check the first and second rotations separately. */
    reset(primary, backup, NULL);
    CHECK(av_scores_init(&t, rows, 10));
    CHECK(av_scorestore_load(&s, &t, &kind) == AV_SCORESTORE_PRIMARY);
    CHECK(kind == AV_SCORE_FORMAT_AGONOIDS && t.count == 10 && !changes);
    for (unsigned i = 0; i < 10; ++i) {
        const char name[] = {'A' + i, 'X', '0' + i};
        CHECK(rows[i].score == 10000 - 1000*i && !memcmp(rows[i].initials, name, 3));
    }
    CHECK(av_scores_insert(&t, 8500, "NEW") == 2);
    CHECK(av_scorestore_save(&s, &t) == AV_SCORESTORE_OK);
    CHECK(matches(P, next) && matches(B, primary) && matches(T, NULL));
    staged = false;
    CHECK(av_scores_init(&t, rows, 10));
    CHECK(av_scorestore_load(&s, &t, &kind) == AV_SCORESTORE_PRIMARY);
    CHECK(kind == AV_SCORE_FORMAT_AGONVEC && t.count == 10);
    CHECK(av_scores_insert(&t, 8500, "TIE") == 3);
    CHECK(av_scorestore_save(&s, &t) == AV_SCORESTORE_OK);
    CHECK(matches(P, last) && matches(B, next) && matches(T, NULL));

    /* Recover from B (invalid or missing P), then from T alone. */
    for (unsigned i = 0; i < 3; ++i) {
        reset(i == 0 ? "bad" : NULL, i == 2 ? NULL : single, i == 2 ? single : NULL);
        CHECK(av_scorestore_load(&s, &t, &kind) ==
              (i == 2 ? AV_SCORESTORE_TEMPORARY : AV_SCORESTORE_BACKUP));
        CHECK(!changes && kind == AV_SCORE_FORMAT_AGONOIDS && t.count == 1 && rows[0].score == 1200);
        CHECK(av_scorestore_save(&s, &t) == AV_SCORESTORE_OK);
        CHECK(matches(P, "AGONVEC-HIGHSCORES-1\nAGONOIDS\n1\nBAK,1200\nEND\n"));
        CHECK(matches(B, single) && matches(T, NULL));
    }
    reset(primary, next, NULL);
    fault = INSTALL;
    CHECK(av_scorestore_load(&s, &t, NULL) == AV_SCORESTORE_PRIMARY);
    CHECK(av_scorestore_save(&s, &t) == AV_SCORESTORE_RESTORED);
    CHECK(triggered && matches(P, primary) && !opened && work[0] == '!' && work[189] == '!');
}

static void faults(void)
{
    /* A short transfer that happens to end on END LF is still not EOF. */
    reset(OLD "!", NULL, NULL);
    fault = SHORT_READ;
    load(AV_SCORESTORE_IO_ERROR, 0);
    for (enum fault f = OPEN; f <= READ_CLOSE; ++f) {
        reset(OLD, BAK, TMP);
        fault = f;
        load(AV_SCORESTORE_BACKUP, 20);
        CHECK(triggered);
        reset("bad", BAK, "");
        fault = f;
        target = B;
        load(AV_SCORESTORE_IO_ERROR, 0);
        for (unsigned i = 0; i < FILES; ++i) {
            reset(OLD, BAK, TMP);
            target = i;
            fault = f;
            save(AV_SCORESTORE_IO_ERROR);
            CHECK(!changes && matches(P, OLD) && matches(B, BAK) && matches(T, TMP));
            load(AV_SCORESTORE_PRIMARY, 10);
        }
    }
    for (enum fault f = WRITE_OPEN; f <= EXTRA; ++f) {
        reset(OLD, BAK, TMP);
        fault = f;
        save(f <= WRITE_CLOSE ? AV_SCORESTORE_WRITE_FAILED : AV_SCORESTORE_VERIFY_FAILED);
        CHECK(matches(P, OLD) && matches(B, BAK));
        load(AV_SCORESTORE_PRIMARY, 10);
    }
    reset(OLD, BAK, NULL);
    fault = REMOVE_B;
    save(AV_SCORESTORE_ROTATE_FAILED);
    CHECK(matches(P, OLD) && matches(B, BAK) && matches(T, NEW));
    load(AV_SCORESTORE_PRIMARY, 10);
    reset(OLD, BAK, NULL);
    fault = MOVE_P_B;
    save(AV_SCORESTORE_ROTATE_FAILED);
    CHECK(matches(P, OLD) && matches(B, NULL) && matches(T, NEW));
    load(AV_SCORESTORE_PRIMARY, 10);
    reset("bad", BAK, NULL);
    fault = REMOVE_P;
    save(AV_SCORESTORE_ROTATE_FAILED);
    CHECK(matches(P, "bad") && matches(B, BAK) && matches(T, NEW));
    load(AV_SCORESTORE_BACKUP, 20);
    reset("bad", BAK, NULL);
    fault = INSTALL;
    save(AV_SCORESTORE_INSTALL_FAILED);
    CHECK(matches(P, NULL) && matches(B, BAK) && matches(T, NEW));
    load(AV_SCORESTORE_BACKUP, 20);
    reset(OLD, BAK, NULL);
    fault = INSTALL;
    save(AV_SCORESTORE_RESTORED);
    CHECK(matches(P, OLD) && matches(B, NULL) && matches(T, NEW));
    load(AV_SCORESTORE_PRIMARY, 10);
    reset(OLD, NULL, NULL);
    fault = RESTORE;
    save(AV_SCORESTORE_RESTORE_FAILED);
    CHECK(matches(P, NULL) && matches(B, OLD) && matches(T, NEW));
    load(AV_SCORESTORE_BACKUP, 10);
    save(AV_SCORESTORE_OK);
    CHECK(matches(P, NEW) && matches(B, OLD));
    reset(NULL, NULL, NULL);
    fault = INSTALL;
    save(AV_SCORESTORE_INSTALL_FAILED);
    load(AV_SCORESTORE_TEMPORARY, UINT32_MAX);
    reset(NULL, "bad", TMP);
    fault = REMOVE_B;
    save(AV_SCORESTORE_PROTECT_FAILED);
    load(AV_SCORESTORE_TEMPORARY, 30);
    reset("bad", "bad", TMP);
    fault = MOVE_T_B;
    save(AV_SCORESTORE_PROTECT_FAILED);
    CHECK(matches(P, "bad") && matches(B, NULL) && matches(T, TMP));
    load(AV_SCORESTORE_TEMPORARY, 30);
    reset(NULL, NULL, TMP);
    fault = SHORT_WRITE;
    save(AV_SCORESTORE_WRITE_FAILED);
    CHECK(matches(P, NULL) && matches(B, TMP));
    load(AV_SCORESTORE_BACKUP, 30);
}

static void bounds(void)
{
    av_score_entry rows[255];
    av_scores table;
    CHECK(av_scores_init(&table, rows, 10));
    reset(NULL, NULL, NULL);
    av_scorestore s = store;
    bool error = true;
    av_score_format kind = AV_SCORE_FORMAT_AGONOIDS;
    CHECK(av_scorestore_load_ex(NULL, &table, &kind, &error) == AV_SCORESTORE_BAD_ARGUMENT);
    CHECK(!error && kind == AV_SCORE_FORMAT_AGONOIDS && !table.count);
    error = true;
    --s.size;
    CHECK(av_scorestore_load_ex(&s, &table, NULL, &error) == AV_SCORESTORE_NO_SPACE && !error);
    CHECK(av_scorestore_load(&s, &table, NULL) == AV_SCORESTORE_NO_SPACE);
    CHECK(av_scorestore_save(&s, &table) == AV_SCORESTORE_NO_SPACE);
    s = store;
    s.primary = "/B";
    CHECK(av_scorestore_save(&s, &table) == AV_SCORESTORE_BAD_ARGUMENT);
    s.primary = s.temporary;
    CHECK(av_scorestore_load(&s, &table, NULL) == AV_SCORESTORE_BAD_ARGUMENT);
    s = store;
    s.game = "invalid";
    CHECK(av_scorestore_save(&s, &table) == AV_SCORESTORE_BAD_ARGUMENT);
    s = store;
    s.backup = "";
    CHECK(av_scorestore_save(&s, &table) == AV_SCORESTORE_BAD_ARGUMENT);
    s = store;
    s.buffer = NULL;
    CHECK(av_scorestore_load(&s, &table, NULL) == AV_SCORESTORE_BAD_ARGUMENT);
    CHECK(av_scorestore_save(NULL, &table) == AV_SCORESTORE_BAD_ARGUMENT);
    CHECK(av_scorestore_load(&store, NULL, NULL) == AV_SCORESTORE_BAD_ARGUMENT);
    table.count = 1;
    rows[0] = (av_score_entry){0, "BAD"};
    CHECK(av_scorestore_save(&store, &table) == AV_SCORESTORE_INVALID_TABLE);
    CHECK(!opens && !changes);

    char guard[AV_SCORECODEC_BUFFER_SIZE(255) + 2];
    s = (av_scorestore){"NEW_GAME-1234567", "/p", "/b", "/t", guard + 1, sizeof guard - 2};
    guard[0] = guard[sizeof guard - 1] = '!';
    CHECK(av_scores_init(&table, rows, 255));
    for (unsigned i = 0; i < 255; ++i) rows[i] = (av_score_entry){UINT32_MAX, "MAX"};
    table.count = 255;
    CHECK(av_scorestore_save(&s, &table) == AV_SCORESTORE_OK);
    CHECK(disk[P].length == 3871 && reads == 121);
    table.count = 0;
    CHECK(av_scorestore_load(&s, &table, NULL) == AV_SCORESTORE_PRIMARY);
    CHECK(table.count == 255 && rows[254].score == UINT32_MAX);
    disk[P].data[disk[P].length++] = '!';
    error = true;
    CHECK(av_scorestore_load_ex(&s, &table, NULL, &error) == AV_SCORESTORE_INVALID && !error);
    CHECK(av_scorestore_load(&s, &table, NULL) == AV_SCORESTORE_INVALID && table.count == 255);
    CHECK(av_scorestore_save(&s, &table) == AV_SCORESTORE_CONFLICT && disk[P].length == 3872);
    CHECK(!opened && guard[0] == '!' && guard[sizeof guard - 1] == '!');
}

int main(void)
{
    load_errors();
    combinations();
    agonoids();
    faults();
    bounds();
    puts("scorestore: OK");
    return 0;
}
