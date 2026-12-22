/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../display_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

/* AGONZONE include/wireframe.h, independent of the shift implementation. */
static int reference(int dx)
{
    return (3 * dx + (dx < 0 ? -2 : 2)) / 4;
}

int main(void)
{
    const char *failure = display_cases();
    if (failure) {
        fprintf(stderr, "display: %s\n", failure);
        return 1;
    }

    av_display normal, wide;
    CHECK(!av_display_init(NULL, AV_ASPECT_4_3));
    CHECK(av_display_init(&normal, AV_ASPECT_4_3));
    CHECK(av_display_init(&wide, AV_ASPECT_16_9));
    CHECK(!av_display_init(&wide, (av_aspect)-1) && wide.wide);
    for (int x = -32768; x <= 32767; ++x) {
        CHECK(av_display_dx(&normal, x) == x);
        CHECK(av_display_dx(&wide, x) == reference(x));
        CHECK(av_display_dy(x) == x);
        CHECK(av_display_y(240, x) == 240 + x);
    }

    /* Visit even and odd origins separately, never using a previous result. */
    for (int pass = 0; pass <= 1; ++pass) {
        for (int i = pass; i <= 4096; i += 2) {
            int offset = (i - 2048) * 15;
            CHECK(av_display_x(&wide, 632, offset) == 632 + reference(offset));
        }
    }
    for (int extent = 0; extent <= 65535; ++extent) {
        int center = av_display_anchor(0, extent, AV_ANCHOR_CENTER);
        CHECK(av_display_anchor(-center, extent, AV_ANCHOR_CENTER) == 0);
        CHECK(center == extent / 2);
        CHECK(av_display_anchor(-center, extent, AV_ANCHOR_END) == extent - center);
    }
    CHECK(av_display_x(&normal, 98302, 32767) == 131069);
    CHECK(av_display_x(&wide, 639, -32) == 615);
    CHECK(av_display_x(&wide, 0, 32) == 24);
    puts("display: OK");
    return 0;
}
