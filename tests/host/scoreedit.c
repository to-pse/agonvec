/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../scoreedit_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static void alphabet(void)
{
    static const char expected[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-!?*&";
    av_scoreedit edit;
    CHECK(av_scoreedit_init(&edit, 0, 120, 0, 0));
    for (unsigned i = 0; i < sizeof expected - 1; ++i) {
        CHECK(edit.initials[0] == expected[i]);
        CHECK(!av_scoreedit_update(&edit, i * 2, AV_INPUT_UP, 0));
        CHECK(!av_scoreedit_update(&edit, i * 2 + 1, 0, 0));
    }
    CHECK(edit.initials[0] == 'A');
    for (unsigned i = 0; i < 256; ++i) {
        CHECK(av_scoreedit_init(&edit, 0, 120, 0, 0));
        char c = i >= 'a' && i <= 'z' ? (char)(i - 'a' + 'A') : (char)i;
        bool confirmed = av_scoreedit_update(&edit, 100, 0, i);
        CHECK(confirmed == (i == '\r'));
        if (confirmed) continue;
        bool valid = c && strchr(expected, c);
        CHECK(valid == av_scores_initial(c));
        CHECK(edit.position == valid && edit.initials[0] == (valid ? c : 'A'));
        CHECK(av_scoreedit_remaining(&edit, 100) == (valid ? 1800 : 1700));
    }
}

int main(void)
{
    const char *failure = scoreedit_cases();
#ifdef TEST_SCOREEDIT_VIEW
    if (!failure) failure = scoreedit_view_cases(AV_ASPECT_4_3);
    if (!failure) failure = scoreedit_view_cases(AV_ASPECT_16_9);
#endif
    if (failure) {
        fprintf(stderr, "scoreedit: %s\n", failure);
        return 1;
    }
    alphabet();
    puts("scoreedit: OK");
    return 0;
}
