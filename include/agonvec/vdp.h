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

/* Optional U32 MOS timing. Set start once before submission and keep it
 * unchanged through completion. Subtract timestamps as uint32_t. */
typedef struct {
    uint32_t start, end;
} av_vdp_fence;

uint32_t av_vdp_now(void);
bool av_vdp_request_measured(av_vdp *vdp, const av_vdp_fence *fence);

enum { AV_VDP_IDLE, AV_VDP_READY, AV_VDP_BLOCKED, AV_VDP_ERROR };

/* Drain explicitly before any implicit drain. Pass the existing gate tick
 * for async completion, NULL for synchronous reception. Only READY (first
 * probe) and BLOCKED (later probe) confirm a GP. See status on ERROR.
 * A pending drain writes end, even on failure; idle/faulted leave it alone. */
uint8_t av_vdp_drain_measured(av_vdp *vdp, av_vdp_fence *fence,
                              const uint32_t *gate);

/* Requires an idle channel. Separate optional flush, then point (0,0).
 * A submitted query writes end; a missing reply latches AV_VDP_TIMEOUT. */
bool av_vdp_pixel_measured(av_vdp *vdp, bool flush, av_vdp_fence *fence);

/* Mode 129, pixel coordinates, cursor off. Leave submits mode 0 and cursor
 * on, even after a synchronization failure, without clearing the error. */
bool av_vdp_enter(av_vdp *vdp);
bool av_vdp_leave(av_vdp *vdp);

/* Externally synchronized: separate mode / pixel coordinates / cursor off
 * and mode / cursor on writes. Both reject PENDING without draining.
 * On TIMEOUT or MISMATCH only leave is allowed: call once for terminal
 * cleanup. It sends both blocks, preserves the fault and returns false. */
bool av_vdp_enter_split(av_vdp *vdp, uint8_t mode);
bool av_vdp_leave_split(av_vdp *vdp, uint8_t mode);

#endif
