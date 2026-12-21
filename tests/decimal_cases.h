/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_DECIMAL_CASES_H
#define AGONVEC_TEST_DECIMAL_CASES_H

#include <agonvec/decimal.h>

/* Run the same boundary cases natively and with 24-bit int on the eZ80. */
static const char *decimal_cases(void)
{
    uint32_t n;
#define ACCEPT(s, lo, hi, want) do { \
    if (!av_decimal_u32(s, sizeof(s)-1, lo, hi, &n) || n != (want)) return "accept " s; \
} while (0)
#define REJECT(s, lo, hi) do { \
    n = 123456789UL; \
    if (av_decimal_u32(s, sizeof(s)-1, lo, hi, &n) || n != 123456789UL) return "reject " s; \
} while (0)
    ACCEPT("0", 0, 0, 0);
    ACCEPT("1", 1, 1, 1);
    ACCEPT("000010", 0, 10, 10);
    ACCEPT("65535", 1, UINT16_MAX, 65535);
    REJECT("65536", 1, UINT16_MAX);
    ACCEPT("65536", 0, UINT32_MAX, 65536UL);
    ACCEPT("16777215", 0, 0xffffffUL, 0xffffffUL);
    REJECT("16777216", 0, 0xffffffUL);
    ACCEPT("16777216", 0x1000000UL, UINT32_MAX, 0x1000000UL);
    ACCEPT("2147483648", 0, UINT32_MAX, 0x80000000UL);
    ACCEPT("4294967295", UINT32_MAX, UINT32_MAX, UINT32_MAX);
    ACCEPT("000000000004294967295", 0, UINT32_MAX, UINT32_MAX);
    REJECT("4294967296", 0, UINT32_MAX);
    REJECT("4294967300", 0, UINT32_MAX);
    REJECT("999999999999999999999999999999999999", 0, UINT32_MAX);
    REJECT("", 0, UINT32_MAX);
    REJECT("-1", 0, UINT32_MAX);
    REJECT("+1", 0, UINT32_MAX);
    REJECT(" 1", 0, UINT32_MAX);
    REJECT("1\t", 0, UINT32_MAX);
    REJECT("1\n", 0, UINT32_MAX);
    REJECT("1,", 0, UINT32_MAX);
    REJECT("1\0x", 0, UINT32_MAX);
    REJECT("0x10", 0, UINT32_MAX);
    REJECT("42x", 0, UINT32_MAX);
    REJECT("1.2", 0, UINT32_MAX);
    REJECT("9", 10, 20);
    REJECT("21", 10, 20);
    REJECT("15", 20, 10);
    ACCEPT("10", 10, 20, 10);
    ACCEPT("20", 10, 20, 20);
#undef ACCEPT
#undef REJECT
    const char row[] = {'A', ',', '0', '4', '2', ','};
    if (!av_decimal_u32(row + 2, 3, 0, 50, &n) || n != 42) return "slice";
    return NULL;
}

#endif
