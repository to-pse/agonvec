/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../decimal_cases.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *failure = decimal_cases();
    if (failure) {
        fprintf(stderr, "decimal: %s\n", failure);
        return 1;
    }
    uint32_t n = 7;
    char field[8192];
    memset(field, '0', sizeof field);
    field[sizeof field - 1] = '8';
    if (av_decimal_u32(NULL, 1, 0, 9, &n) || n != 7 ||
        av_decimal_u32("1", 1, 0, 9, NULL) ||
        !av_decimal_u32(field, sizeof field, 0, 9, &n) || n != 8)
        return 1;
    memset(field, '9', sizeof field);
    if (av_decimal_u32(field, sizeof field, 0, UINT32_MAX, &n) || n != 8) return 1;
    puts("decimal: OK");
    return 0;
}
