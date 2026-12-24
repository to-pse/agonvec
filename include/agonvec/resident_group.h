/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_RESIDENT_GROUP_H
#define AGONVEC_RESIDENT_GROUP_H

#include <agonvec/resident.h>

/* CHECKED: replaceable. SOURCE: checked, write once, eligible for COPY_REF.
 * EXCLUSIVE: caller-reserved, destructive WRITE only, no claim or probe. */
enum { AV_RESIDENT_CHECKED, AV_RESIDENT_SOURCE, AV_RESIDENT_EXCLUSIVE };

typedef struct {
    unsigned first;
    uint8_t count, mode;
    uint8_t owned, filled; /* Private prefixes. A marker is owned but not filled. */
} av_resident_range;

typedef struct {
    av_vdp *vdp;
    av_resident_range *ranges;
    uint8_t count, status;
} av_resident_group;

/* Zero-initialize the group. Lend 1..255 sorted disjoint ranges through
 * release. Never edit or copy live state. Submission only: the caller
 * completes setup and release on this same transport, e.g. with
 * av_vdp_pixel_measured. No group call consumes a pending GP. */
bool av_resident_group_init(av_resident_group *group, av_vdp *vdp,
                            av_resident_range *ranges, unsigned count);
bool av_resident_group_claim(av_resident_group *group, unsigned id);
bool av_resident_group_home(av_resident_group *group);
bool av_resident_group_verify(av_resident_group *group, unsigned id, size_t length);

/* Borrow immutable packets until return. Both WRITE forms replace contents.
 * Packed: exactly CLEAR + WRITE + data. Spans: 6-byte CLEAR and 8-byte
 * WRITE header, or NULL and one combined 14-byte header, then data. */
bool av_resident_group_write(av_resident_group *group, unsigned id,
                             const uint8_t *block, size_t size);
bool av_resident_group_write_spans(av_resident_group *group, unsigned id,
                                   const uint8_t *clear, const uint8_t *header,
                                   const uint8_t *data, size_t length);
/* Exactly COPY_REF + one or more earlier filled SOURCE IDs + 0xffff. */
bool av_resident_group_view(av_resident_group *group, unsigned id,
                            const uint8_t *block, size_t size);

/* CLEAR the highest owned ID or release all remaining IDs. Either starts
 * teardown. Emergency is terminal and only valid after timeout/mismatch. */
bool av_resident_group_clear(av_resident_group *group, unsigned id);
bool av_resident_group_release(av_resident_group *group);
bool av_resident_group_emergency(av_resident_group *group);

#endif
