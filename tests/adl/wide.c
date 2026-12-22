/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/csv_wide.h>
#include <string.h>
#ifdef AGONDEV
#include <agon/mos.h>
#else
#include <stdio.h>
#endif

static const struct vector {
    av_csv_u48 n, d;
    uint16_t factor;
    uint8_t decimals, negative, nearest;
    const char *line;
} cases[] = {
#include "wide_vectors.inc"
};

int main(void)
{
    av_csv_writer w;
    size_t bytes;
    char text[64];
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        const struct vector *v = cases + i;
        if (!av_csv_begin(&w, text, sizeof text) || !av_csv_wide(&w, v->n) ||
            !av_csv_ratio(&w, v->n, v->d, v->factor, v->decimals, v->negative,
                          v->nearest ? AV_CSV_NEAREST : AV_CSV_FLOOR) ||
            !av_csv_finish(&w, 2, &bytes) || strcmp(text, v->line)) {
#ifdef AGONDEV
            mos_puts("wide: FAIL ", 0, 0);
            mos_puts(v->line, 0, 0);
#else
            fprintf(stderr, "wide: FAIL %u: expected %s", i, v->line);
#endif
            return 1;
        }
    }
    av_csv_begin(&w, text, sizeof text);
    if (av_csv_ratio(&w, cases[0].n, cases[0].d, 1, 2, false, AV_CSV_FLOOR) ||
        w.error != AV_CSV_RANGE) return 1;
#ifdef AGONDEV
    mos_puts("wide: OK\r\n", 0, 0);
#else
    puts("wide: OK");
#endif
    return 0;
}
