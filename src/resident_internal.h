/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_RESIDENT_INTERNAL_H
#define AGONVEC_RESIDENT_INTERNAL_H

#include <agonvec/resident.h>

/* CLEAR 65535 would clear every buffer. Check before narrowing IDs. */
static inline bool av_resident_range_valid(unsigned first, unsigned count)
{
    return count && count <= UINT8_MAX && first <= UINT16_MAX - count;
}

static inline bool av_resident_contains(unsigned first, unsigned count, unsigned id)
{
    return id - first < count;
}

enum { AV_BUFFER_WRITE = 0, AV_BUFFER_CLEAR = 2, AV_BUFFER_CREATE = 3,
       AV_BUFFER_COPY_REF = 0x19 };
#define AV_BUFFER_COMMAND(id, op) 23, 0, 0xa0, (uint8_t)(id), (uint8_t)((id) >> 8), (op)

bool av_resident_probe(av_vdp *vdp, unsigned id, unsigned length);
bool av_resident_claim(av_vdp *vdp, unsigned id);
extern const uint8_t av_resident_home;

/* Only after validating the complete operation and authorizing its target.
 * Constant sizes let the bank path omit unused packet boundaries. */
static inline __attribute__((always_inline))
bool av_resident_submit(av_vdp *vdp, const uint8_t *header, size_t size,
                        const uint8_t *data, size_t length, bool external)
{
    if (!av_vdp_send(vdp, header, size)) return false;
    if (!length) return true; /* The first block already contained everything. */
    if (external && vdp->status != AV_VDP_OK) return false;
    return av_vdp_send(vdp, data, length);
}

static inline bool av_resident_clear(av_vdp *vdp, unsigned id)
{
    uint8_t clear[] = {AV_BUFFER_COMMAND(id, AV_BUFFER_CLEAR)};
    return av_vdp_send(vdp, clear, sizeof clear);
}

#endif
