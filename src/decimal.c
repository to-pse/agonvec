/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Bounded decimal accumulation adapted from AGONZONE src/highscore.c. */
#include <agonvec/decimal.h>

bool av_decimal_u32(const char *field, size_t length, uint32_t minimum,
                    uint32_t maximum, uint32_t *out)
{
    if (!field || !length || !out || minimum > maximum) return false;
    uint32_t value = 0;
    for (size_t i = 0; i < length; ++i) {
        unsigned digit = (unsigned)(field[i] - '0');
        if (digit > 9 || value > UINT32_MAX / 10 ||
            (value == UINT32_MAX / 10 && digit > UINT32_MAX % 10))
            return false;
        value = value * 10 + digit;
    }
    if (value < minimum || value > maximum) return false;
    *out = value;
    return true;
}
