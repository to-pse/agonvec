/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_RESIDENT_H
#define AGONVEC_RESIDENT_H

#include <agonvec/plot.h>
#include <agonvec/vdp.h>

enum {
    AV_RESIDENT_EMPTY, AV_RESIDENT_LOADING, AV_RESIDENT_READY,
    AV_RESIDENT_BUSY, AV_RESIDENT_VERIFY, AV_RESIDENT_TRANSPORT
};

/* Literal length probes must stop before the scrolling bottom row. */
enum { AV_RESIDENT_MAX_BYTES = 80 * 59 - 1 };

/* Zero-initialize. One ascending ID range on an exclusive VDP stream.
 * Read status and owned; never copy or reinitialize a live bank. */
typedef struct {
    av_vdp *vdp;
    unsigned first;
    uint8_t count, owned, status;
} av_resident;

/* Plan 1..255 IDs below 65535. Actual claims occur in upload/view order
 * on the hidden page of mode 129 with the default 80x60 text viewport. */
bool av_resident_init(av_resident *bank, av_vdp *vdp, unsigned first, unsigned count);
bool av_resident_upload(av_resident *bank, const uint8_t *data, size_t length);

/* COPY_REF uses earlier IDs of this bank, in order, including repeats.
 * Supply the expected total length in bytes. */
bool av_resident_view(av_resident *bank, const uint16_t *ids, size_t count, size_t length);

/* Append a CALL or an absolute MOVE and CALL to a writer, without sending.
 * Use signed 16-bit origins. Success invalidates the predicted pen. */
bool av_resident_call(av_plot_writer *w, const av_resident *bank, unsigned id);
bool av_resident_at(av_plot_writer *w, const av_resident *bank, unsigned id, int x, int y);

/* Also use after partial setup. Retain the bank on transport failure. */
bool av_resident_release(av_resident *bank);

#endif
