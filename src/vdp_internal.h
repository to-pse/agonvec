/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_VDP_INTERNAL_H
#define AGONVEC_VDP_INTERNAL_H

#include <agonvec/vdp.h>

/* Bounded text cursor query for literal resident-buffer probes. */
bool av_vdp_cursor(av_vdp *vdp, uint8_t *x, uint8_t *y);

#endif
