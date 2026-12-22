/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_SCORECODEC_CASES_H
#define AGONVEC_TEST_SCORECODEC_CASES_H

#include <agonvec/scorecodec.h>
#include <string.h>

#define VEC_HEADER "AGONVEC-HIGHSCORES-1\n"
#define ZONE_HEADER "AGONZONE-HIGHSCORES-1\n"
#define OIDS_HEADER "AGONOIDS-HIGHSCORES-1\n"
#define TEN_ROWS "MAX,4294967295\n A ,2147483648\nB-!,2147483648\n?.*,2147483647\n" \
                 "&9Z,16777216\n   ,16777215\nMID,8388608\nLOW,8388607\nTWO,2\nONE,1\n"
#define TOP_TEN VEC_HEADER "AGONZONE\n10\n" TEN_ROWS "END\n"
#define SPAN(literal) (literal), (sizeof(literal) - 1)

static const char *scorecodec_cases(void)
{
    static av_score_entry entries[10], saved[10];
    static char output[sizeof TOP_TEN + 1];
    av_scores t;
    av_score_format format;
    size_t written;
    if (!av_scores_init(&t, entries, 10)) return "init";
    if (av_scorecodec_decode(&t, "AGONOIDS", SPAN(OIDS_HEADER TEN_ROWS), &format) ||
        format != AV_SCORE_FORMAT_AGONOIDS || t.count != 10 ||
        entries[0].score != UINT32_MAX || entries[1].score != 0x80000000UL ||
        entries[4].score != 0x01000000UL || entries[5].score != 0x00ffffffUL ||
        entries[9].score != 1 || !av_scores_valid(&t)) return "oids";
    memcpy(saved, entries, sizeof saved);
    if (av_scorecodec_decode(&t, "AGONZONE", SPAN(ZONE_HEADER TEN_ROWS "END\n"), &format) ||
        format != AV_SCORE_FORMAT_AGONZONE || t.count != 10 ||
        memcmp(saved, entries, sizeof saved)) return "zone";

    memset(output, '!', sizeof output);
    if (av_scorecodec_encode(&t, "AGONZONE", output + 1, sizeof TOP_TEN - 2, &written)
        != AV_SCORECODEC_NO_SPACE || written || output[0] != '!' ||
        output[sizeof TOP_TEN - 1] != '!') return "short";
    if (av_scorecodec_encode(&t, "AGONZONE", output + 1, sizeof TOP_TEN - 1, &written) ||
        written != sizeof TOP_TEN - 1 || memcmp(output + 1, TOP_TEN, written) ||
        output[0] != '!' || output[sizeof TOP_TEN] != '!') return "bytes";
    memset(entries, 0, sizeof entries);
    if (!av_scores_init(&t, entries, 10) ||
        av_scorecodec_decode(&t, "AGONZONE", output + 1, written, &format) ||
        format != AV_SCORE_FORMAT_AGONVEC || t.count != 10 ||
        memcmp(saved, entries, sizeof saved)) return "roundtrip";
    if (av_scorecodec_decode(&t, "AGONOIDS", SPAN(TOP_TEN), &format) != AV_SCORECODEC_WRONG_GAME ||
        av_scorecodec_decode(&t, "AGONZONE", SPAN(ZONE_HEADER "ABC,1\n"), &format)
            != AV_SCORECODEC_INVALID_DATA ||
        av_scorecodec_decode(&t, "AGONZONE", SPAN(VEC_HEADER "AGONZONE\n2\nAAA,1\nBBB,2\nEND\n"),
                             &format) != AV_SCORECODEC_INVALID_DATA ||
        av_scorecodec_decode(&t, "AGONOIDS", SPAN(OIDS_HEADER "ABC,4294967296\n"), &format)
            != AV_SCORECODEC_INVALID_DATA) return "reject";
    if (format != AV_SCORE_FORMAT_AGONVEC || t.count != 10 ||
        memcmp(saved, entries, sizeof saved)) return "atomic";
    return NULL;
}

#endif
