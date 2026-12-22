/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_CSV_WIDE_H
#define AGONVEC_CSV_WIDE_H

#include <agonvec/csv.h>

typedef struct { uint32_t lo; uint16_t hi; } av_csv_u48;
typedef enum { AV_CSV_FLOOR, AV_CSV_NEAREST } av_csv_round;

bool av_csv_wide(av_csv_writer *w, av_csv_u48 n);
/* Round the magnitude once, then apply the sign. Zero divisor emits an empty field. */
bool av_csv_ratio(av_csv_writer *w, av_csv_u48 magnitude, av_csv_u48 divisor,
                  uint16_t factor, uint8_t decimals, bool negative, av_csv_round rounding);

#endif
