/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "csv_wide.h"

static void scale(uint8_t *p, unsigned factor)
{
    unsigned carry = 0; /* At most 0xffff * 0x100 - 1, including carry. */
    for (unsigned i = 0; i < CSV_LIMBS; ++i) {
        carry += p[i] * factor;
        p[i] = (uint8_t)carry;
        carry >>= 8;
    }
}

static unsigned shift(uint8_t *p, unsigned bit)
{
    for (unsigned i = 0; i < CSV_LIMBS; ++i) {
        unsigned x = ((unsigned)p[i] << 1) | bit;
        p[i] = (uint8_t)x;
        bit = x >> 8;
    }
    return bit;
}

static bool at_least(const uint8_t *a, const uint8_t *b)
{
    for (unsigned i = CSV_LIMBS; i; --i)
        if (a[i - 1] != b[i - 1]) return a[i - 1] > b[i - 1];
    return true;
}

bool av_csv_ratio(av_csv_writer *w, av_csv_u48 magnitude, av_csv_u48 divisor,
                  uint16_t factor, uint8_t decimals, bool negative, av_csv_round rounding)
{
    if (!w || w->error) return false;
    if (decimals > 1 || (rounding != AV_CSV_FLOOR && rounding != AV_CSV_NEAREST)) {
        w->error = AV_CSV_RANGE;
        return false;
    }
    if (!divisor.hi && !divisor.lo) return av_csv_empty(w);
    uint8_t q[CSV_LIMBS] = {0}, d[CSV_LIMBS] = {0}, rem[CSV_LIMBS] = {0};
    av_csv_unpack(q, &magnitude);
    av_csv_unpack(d, &divisor);
    scale(q, factor);
    if (decimals) scale(q, 10);
    /* Each consumed dividend bit frees a low bit for the quotient. */
    for (unsigned bit = 0; bit < 8 * CSV_LIMBS; ++bit) {
        shift(rem, shift(q, 0));
        if (at_least(rem, d)) {
            unsigned borrow = 0;
            for (unsigned i = 0; i < CSV_LIMBS; ++i) {
                unsigned sub = d[i] + borrow;
                borrow = rem[i] < sub;
                rem[i] -= sub;
            }
            q[0] |= 1;
        }
    }
    if (rounding == AV_CSV_NEAREST) {
        shift(rem, 0);
        if (at_least(rem, d)) {
            for (unsigned i = 0; i < CSV_LIMBS; ++i)
                if (++q[i]) break;
        }
    }
    return av_csv_decimal(w, q, decimals, negative);
}
