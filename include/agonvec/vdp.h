/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_VDP_H
#define AGONVEC_VDP_H

#include <agonvec/clock.h>
#include <stddef.h>

enum { AV_VDP_OK, AV_VDP_PENDING, AV_VDP_TIMEOUT, AV_VDP_MISMATCH };

/* One owner for the ordered stream. Read status; other fields are private. */
typedef struct {
    const volatile uint8_t *gp;
    av_tick start;
    uint8_t last, status;
} av_vdp;

/* Start on a quiescent channel. Reinitialization cannot repair lost replies. */
void av_vdp_init(av_vdp *vdp);

/* One binary MOS write, 1..65535 bytes. Reject invalid spans before draining.
 * The caller may reuse the bytes on return. No VDP execution guarantee. */
bool av_vdp_send(av_vdp *vdp, const uint8_t *data, size_t length);

/* Append these bytes to the last block or send separately. */
extern const uint8_t av_vdp_swap[3];

/* Request one General Poll. Drain explicitly at boundaries or before other
 * output; send also drains automatically before the first following block. */
bool av_vdp_request(av_vdp *vdp);
bool av_vdp_drain(av_vdp *vdp);

/* Synchronous point (0,0) fence, optionally preceded by a drawing flush. */
bool av_vdp_pixel(av_vdp *vdp, bool flush);

/* Mode 129, pixel coordinates, cursor off. Leave submits mode 0 and cursor
 * on, even after a synchronization failure, without clearing the error. */
bool av_vdp_enter(av_vdp *vdp);
bool av_vdp_leave(av_vdp *vdp);

#endif
