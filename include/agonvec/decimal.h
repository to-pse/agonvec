/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_DECIMAL_H
#define AGONVEC_DECIMAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Exactly length ASCII digits, inclusive bounds. No sign, whitespace or NUL.
 * The field need not be terminated. Failure leaves *out unchanged. */
bool av_decimal_u32(const char *field, size_t length, uint32_t minimum,
                    uint32_t maximum, uint32_t *out);

#endif
