/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_VDP_INTERNAL_H
#define AGONVEC_VDP_INTERNAL_H

#include <agonvec/vdp.h>

/* Bounded text cursor query for literal resident-buffer probes. */
bool av_vdp_cursor(av_vdp *vdp, uint8_t *x, uint8_t *y);

/* Checked setup only. Live audio uses the ordinary binary transport. */
bool av_vdp_audio_request(av_vdp *vdp, const uint8_t *packet, size_t length);
void av_vdp_audio_idle(uint8_t channel);

#endif
