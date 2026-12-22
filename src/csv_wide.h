/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_PRIVATE_CSV_WIDE_H
#define AGONVEC_PRIVATE_CSV_WIDE_H

#include <agonvec/csv_wide.h>

/* Little-endian limbs: 48 bits times 65535 times 10 fits in 68 bits. */
enum { CSV_LIMBS = 9 };
void av_csv_unpack(uint8_t *p, const av_csv_u48 *n);
bool av_csv_decimal(av_csv_writer *w, uint8_t *p, uint8_t decimals, bool negative);

#endif
