/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../plot_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static void capacities(void)
{
    uint8_t bytes[24], before[24];
    av_plot_writer w;
    CHECK(!av_plot_init(NULL, bytes, sizeof bytes));
    CHECK(!av_plot_init(&w, NULL, 0));
    CHECK(!av_plot_init(&w, bytes, SIZE_MAX));
    for (size_t cap = 0; cap <= 18; ++cap) {
        memset(bytes, 0x5C, sizeof bytes);
        memcpy(before, bytes, sizeof bytes);
        CHECK(av_plot_init(&w, bytes + 3, cap));
        CHECK(av_plot_line(&w, 1, 2, 3, 4, AV_PLOT_DIRECTED) == (cap >= 12));
        if (cap < 12) {
            CHECK(!w.known && av_plot_size(&w) == 0 && !memcmp(bytes, before, sizeof bytes));
            CHECK(av_plot_absolute(&w, AV_PLOT_MOVE, 3, 4) == (cap >= 6));
            CHECK(av_plot_size(&w) == (cap >= 6 ? 6 : 0));
            if (cap < 6) CHECK(!w.known && !memcmp(bytes, before, sizeof bytes));
        } else {
            memcpy(before, bytes, sizeof bytes);
            CHECK(av_plot_line(&w, 3, 4, 3, 4, AV_PLOT_REVERSIBLE) == (cap == 18));
            CHECK(av_plot_size(&w) == (cap == 18 ? 18 : 12));
            CHECK(w.known && w.x == 3 && w.y == 4);
            if (cap < 18) CHECK(!memcmp(bytes, before, sizeof bytes));
        }
        for (size_t i = 0; i < sizeof bytes; ++i)
            if (i < 3 || i >= 3 + cap) CHECK(bytes[i] == 0x5C);
    }
}

static void independent(void)
{
    uint8_t a[12], b[6];
    av_plot_writer first, second;
    CHECK(av_plot_init(&first, a, sizeof a) && av_plot_init(&second, b, sizeof b));
    CHECK(av_plot_absolute(&first, AV_PLOT_DRAW, -20, 33));
    CHECK(av_plot_relative(&second, AV_PLOT_MOVE, 20, -33));
    CHECK(!second.known && first.known && first.x == -20 && first.y == 33);
    av_plot_reset(&second);
    CHECK(av_plot_line(&first, 7, 9, -20, 33, AV_PLOT_REVERSIBLE));
    CHECK(first.x == 7 && first.y == 9 && av_plot_size(&first) == 12);
    CHECK(!av_plot_size(&second) && b[1] == 0 && a[7] == 5);
}

int main(void)
{
    const char *failure = plot_cases();
    if (failure) {
        fprintf(stderr, "plot: %s\n", failure);
        return 1;
    }
    capacities();
    independent();
    puts("plot: OK");
    return 0;
}
