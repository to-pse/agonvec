/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "csv_wide.h"

void av_csv_unpack(uint8_t *p, const av_csv_u48 *n)
{
    uint32_t low = n->lo;
    for (unsigned i = 0; i < 4; ++i) {
        p[i] = (uint8_t)low;
        low >>= 8;
    }
    p[4] = (uint8_t)n->hi;
    p[5] = n->hi >> 8;
}

bool av_csv_decimal(av_csv_writer *w, uint8_t *p, uint8_t decimals, bool negative)
{
    char text[25], *s = text + sizeof text;
    *--s = 0;
    unsigned len = CSV_LIMBS;
    while (len && !p[len - 1]) --len;
    if (!len) negative = false;
    do {
        unsigned rem = 0;
        for (unsigned i = len; i; --i) {
            unsigned x = (rem << 8) | p[i - 1];
            p[i - 1] = x / 10;
            rem = x % 10;
        }
        if (len && !p[len - 1]) --len;
        *--s = (char)('0' + rem);
        if (decimals) {
            *--s = '.';
            decimals = 0;
            if (!len) *--s = '0';
        }
    } while (len);
    if (negative) *--s = '-';
    return av_csv_token(w, s, sizeof text - 1);
}

bool av_csv_wide(av_csv_writer *w, av_csv_u48 n)
{
    uint8_t bytes[CSV_LIMBS] = {0};
    av_csv_unpack(bytes, &n);
    return av_csv_decimal(w, bytes, 0, false);
}
