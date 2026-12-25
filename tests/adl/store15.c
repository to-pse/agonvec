/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/scorestore.h>
#include <agon/mos.h>

_Static_assert(sizeof(av_scorestore) == 18 && sizeof(FIL) == 36, "ADL store sizes");
_Static_assert(sizeof(av_scorestore_result) == 1, "ADL result size");

/* Run only via check_scorestore.py, on its disposable SD image. */
static char work[190];
static av_score_entry rows[10];
#define STORE(name, game, ext) \
    {game, "/" name ext, "/" name ".bak", "/" name ".tmp", work + 1, 188}

static const char *run(void)
{
    static const av_scorestore zone = STORE("z15", "AGONZONE", ".hi");
    static const av_scorestore oids = STORE("a15", "AGONOIDS", ".his");
    static const av_scorestore broken = STORE("b15", "AGONZONE", ".hi");
    static const av_scorestore missing = STORE("m15", "AGONZONE", ".hi");
    static const av_scorestore large = STORE("l15", "AGONZONE", ".hi");
    static const av_scorestore full = STORE("full", "AGONOIDS", ".his");
    static const av_scorestore pair = STORE("pair", "AGONOIDS", ".his");
    static const av_scorestore recover = STORE("recover", "AGONOIDS", ".his");
    static const av_scorestore sole = STORE("sole", "AGONOIDS", ".his");
    static const av_scorestore mixed = STORE("mixed", "AGONOIDS", ".his");
    av_scores t;
    av_score_format format;
    bool io = true;
    work[0] = work[189] = '!';
    if (!av_scores_init(&t, rows, 10)) return "init";
    if (av_scorestore_load_ex(&zone, &t, &format, &io) != AV_SCORESTORE_PRIMARY || io ||
        format != AV_SCORE_FORMAT_AGONZONE || t.count != 1 || rows[0].score != 123)
        return "legacy zone";
    if (ffs_rename(zone.primary, zone.backup) != FR_EXIST ||
        ffs_unlink(missing.primary) != FR_NO_FILE) return "FatFS results";
    if (av_scores_insert(&t, UINT32_MAX, " A ") != 0 ||
        av_scorestore_save(&zone, &t) != AV_SCORESTORE_OK) return "rotate";
    if (!av_scores_init(&t, rows, 10) ||
        av_scorestore_load(&zone, &t, &format) != AV_SCORESTORE_PRIMARY ||
        format != AV_SCORE_FORMAT_AGONVEC || t.count != 2 || rows[0].score != UINT32_MAX ||
        rows[1].score != 123) return "reload";
    if (av_scorestore_load(&oids, &t, &format) != AV_SCORESTORE_TEMPORARY ||
        format != AV_SCORE_FORMAT_AGONOIDS || t.count != 1 || rows[0].score != 456 ||
        av_scorestore_save(&oids, &t) != AV_SCORESTORE_OK) return "protect";
    if (av_scorestore_load(&broken, &t, NULL) != AV_SCORESTORE_BACKUP ||
        rows[0].score != 789 || av_scorestore_save(&broken, &t) != AV_SCORESTORE_OK)
        return "invalid primary";
    /* A missing parent directory is FR_NO_PATH, not FR_NO_FILE. */
    av_scorestore inaccessible = missing;
    inaccessible.primary = "/absent/m15.hi";
    if (av_scorestore_load_ex(&inaccessible, &t, &format, &io) != AV_SCORESTORE_BACKUP ||
        !io || format != AV_SCORE_FORMAT_AGONVEC || rows[0].score != 321) return "I/O fallback";
    if (av_scorestore_load_ex(&missing, &t, &format, &io) != AV_SCORESTORE_BACKUP ||
        io || format != AV_SCORE_FORMAT_AGONVEC || rows[0].score != 321) return "missing primary";
    if (av_scorestore_load_ex(&large, &t, &format, &io) != AV_SCORESTORE_INVALID ||
        io || format != AV_SCORE_FORMAT_AGONVEC || t.count != 1 || rows[0].score != 321)
        return "excess";
    if (ffs_unlink(large.primary) != FR_OK ||
        ffs_rename("/fit15.hi", large.primary) != FR_OK ||
        av_scorestore_load(&large, &t, NULL) != AV_SCORESTORE_PRIMARY ||
        t.count != 10 || rows[9].score != UINT32_MAX ||
        av_scorestore_save(&large, &t) != AV_SCORESTORE_OK) return "full buffer";
    /* Leave the maximum-size CRLF file untouched for the host to compare. */
    if (av_scorestore_load(&full, &t, &format) != AV_SCORESTORE_PRIMARY ||
        format != AV_SCORE_FORMAT_AGONOIDS || t.count != 10 || rows[9].score != UINT32_MAX)
        return "CRLF load";
    if (av_scorestore_load(&pair, &t, &format) != AV_SCORESTORE_PRIMARY ||
        format != AV_SCORE_FORMAT_AGONOIDS || t.count != 2 || rows[0].score != 900 ||
        av_scores_insert(&t, 800, "NEW") != 1 ||
        av_scorestore_save(&pair, &t) != AV_SCORESTORE_OK) return "CRLF rotation";
    if (av_scorestore_load(&recover, &t, NULL) != AV_SCORESTORE_BACKUP ||
        t.count != 1 || rows[0].score != 500 ||
        av_scorestore_save(&recover, &t) != AV_SCORESTORE_OK) return "CRLF backup";
    if (av_scorestore_load(&sole, &t, NULL) != AV_SCORESTORE_TEMPORARY ||
        t.count != 1 || rows[0].score != 500 ||
        av_scorestore_save(&sole, &t) != AV_SCORESTORE_OK) return "CRLF temporary";
    if (av_scorestore_load(&mixed, &t, &format) != AV_SCORESTORE_PRIMARY ||
        format != AV_SCORE_FORMAT_AGONOIDS || t.count != 2 ||
        av_scorestore_save(&mixed, &t) != AV_SCORESTORE_OK ||
        av_scorestore_load(&mixed, &t, &format) != AV_SCORESTORE_PRIMARY ||
        format != AV_SCORE_FORMAT_AGONVEC || t.count != 2 ||
        av_scores_insert(&t, 700, "TIE") != 2 ||
        av_scorestore_save(&mixed, &t) != AV_SCORESTORE_OK) return "second rotation";
    return work[0] == '!' && work[189] == '!' ? NULL : "guard";
}

int main(void)
{
    const char *failure = run();
    mos_puts("store15: ", 0, 0);
    mos_puts(failure ? failure : "OK", 0, 0);
    mos_puts("\r\n", 0, 0);
    return failure != NULL;
}
