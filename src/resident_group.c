/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/resident_group.h>
#include <agon/mos.h>
#include "resident_internal.h"

bool av_resident_group_init(av_resident_group *g, av_vdp *vdp,
                            av_resident_range *ranges, unsigned count)
{
    if (!g || g->status != AV_RESIDENT_EMPTY || !vdp || !vdp->gp ||
        vdp->status > AV_VDP_PENDING || !ranges || !count || count > UINT8_MAX)
        return false;
    unsigned next = 0;
    for (av_resident_range *r = ranges; r != ranges + count; ++r) {
        if (!av_resident_range_valid(r->first, r->count) || r->first < next ||
            r->mode > AV_RESIDENT_EXCLUSIVE) return false;
        next = r->first + r->count;
    }
    for (av_resident_range *r = ranges; r != ranges + count; ++r)
        r->owned = r->filled = 0;
    g->vdp = vdp;
    g->ranges = ranges;
    g->count = count;
    g->status = AV_RESIDENT_LOADING;
    return true;
}

static av_resident_range *find(const av_resident_group *g, unsigned id)
{
    av_resident_range *r = g->ranges;
    for (uint8_t left = g->count; left; --left, ++r) {
        if (id < r->first) break;
        if (av_resident_contains(r->first, r->count, id)) return r;
    }
    return NULL;
}

static bool idle(const av_resident_group *g)
{
    return g && g->status != AV_RESIDENT_EMPTY && g->status != AV_RESIDENT_TRANSPORT &&
           g->vdp->status == AV_VDP_OK;
}

static av_resident_range *active(av_resident_group *g, unsigned id)
{
    return idle(g) && g->status == AV_RESIDENT_LOADING ? find(g, id) : NULL;
}

static bool failed(av_resident_group *g, uint8_t reason)
{
    g->status = g->vdp->status == AV_VDP_OK ? reason : AV_RESIDENT_TRANSPORT;
    return false;
}

bool av_resident_group_claim(av_resident_group *g, unsigned id)
{
    av_resident_range *r = active(g, id);
    if (!r || r->mode == AV_RESIDENT_EXCLUSIVE || r->owned != r->filled ||
        id != r->first + r->owned) return false;
    if (!av_resident_claim(g->vdp, id)) return failed(g, AV_RESIDENT_BUSY);
    ++r->owned;
    return true;
}

bool av_resident_group_home(av_resident_group *g)
{
    if (!idle(g)) return false;
    return (av_vdp_send(g->vdp, &av_resident_home, 1) && g->vdp->status == AV_VDP_OK) ||
           failed(g, AV_RESIDENT_TRANSPORT);
}

bool av_resident_group_verify(av_resident_group *g, unsigned id, size_t length)
{
    av_resident_range *r = active(g, id);
    if (!r || r->mode == AV_RESIDENT_EXCLUSIVE || id - r->first >= r->filled ||
        !length || length > AV_RESIDENT_MAX_BYTES) return false;
    return av_resident_probe(g->vdp, id, length) || failed(g, AV_RESIDENT_VERIFY);
}

/* Only filled SOURCE slots can acquire dependents. Keeping those immutable
 * avoids a reference graph, including for repeated or nested references. */
static av_resident_range *target(av_resident_group *g, unsigned id)
{
    av_resident_range *r = active(g, id);
    if (!r) return NULL;
    unsigned slot = id - r->first;
    if (r->mode == AV_RESIDENT_EXCLUSIVE) return slot <= r->filled ? r : NULL;
    if (slot >= r->owned || (r->mode == AV_RESIDENT_SOURCE && slot < r->filled))
        return NULL;
    return r;
}

static unsigned word(const uint8_t *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static bool command(const uint8_t *p, unsigned id, uint8_t op)
{
    return p[0] == 23 && !p[1] && p[2] == 0xa0 && word(p + 3) == id && p[5] == op;
}

static bool submit(av_resident_group *g, av_resident_range *r, unsigned id,
                   const uint8_t *header, size_t size, const uint8_t *data, size_t length)
{
    if (!av_resident_submit(g->vdp, header, size, data, length, true))
        return failed(g, AV_RESIDENT_TRANSPORT);
    if (id == r->first + r->filled) {
        ++r->filled;
        r->owned = r->filled;
    }
    return g->vdp->status == AV_VDP_OK || failed(g, AV_RESIDENT_TRANSPORT);
}

static bool write_header(const uint8_t *clear, const uint8_t *write,
                         unsigned id, size_t length)
{
    return command(clear, id, AV_BUFFER_CLEAR) && command(write, id, AV_BUFFER_WRITE) &&
           word(write + 6) == length;
}

bool av_resident_group_write(av_resident_group *g, unsigned id,
                             const uint8_t *block, size_t size)
{
    av_resident_range *r = target(g, id);
    if (!r || !block || size <= 14 || size > UINT16_MAX ||
        !write_header(block, block + 6, id, size - 14)) return false;
    return submit(g, r, id, block, size, NULL, 0);
}

bool av_resident_group_write_spans(av_resident_group *g, unsigned id,
                                   const uint8_t *clear, const uint8_t *header,
                                   const uint8_t *data, size_t length)
{
    av_resident_range *r = target(g, id);
    if (!r || !header || !data || !length || length > UINT16_MAX ||
        !write_header(clear ? clear : header, clear ? header : header + 6, id, length))
        return false;
    if (clear && (!av_vdp_send(g->vdp, clear, 6) || g->vdp->status != AV_VDP_OK))
        return failed(g, AV_RESIDENT_TRANSPORT);
    return submit(g, r, id, header, clear ? 8 : 14, data, length);
}

bool av_resident_group_view(av_resident_group *g, unsigned id,
                            const uint8_t *block, size_t size)
{
    av_resident_range *r = target(g, id);
    if (!r || r->mode == AV_RESIDENT_EXCLUSIVE || !block || size < 10 ||
        size > UINT16_MAX || (size & 1) || !command(block, id, AV_BUFFER_COPY_REF) ||
        word(block + size - 2) != UINT16_MAX) return false;
    /* Consecutive points often come from the same source range. */
    const av_resident_range *s = NULL;
    for (const uint8_t *p = block + 6; p != block + size - 2; p += 2) {
        unsigned src = word(p);
        if (src >= id) return false;
        if (s && av_resident_contains(s->first, s->filled, src)) continue;
        s = find(g, src);
        if (!s || s->mode != AV_RESIDENT_SOURCE || src - s->first >= s->filled)
            return false;
    }
    return submit(g, r, id, block, size, NULL, 0);
}

/* Descending IDs are a reverse topological order even after late claims.
 * A returned MOS write retires that ID, including on an interrupted release. */
static bool drop(av_resident_group *g, unsigned id, bool all, bool emergency)
{
    for (av_resident_range *r = g->ranges + g->count; r != g->ranges;) {
        --r;
        while (r->owned) {
            unsigned last = r->first + r->owned - 1;
            if (!all && id != last) return false;
            if (emergency) {
                /* Like mode restoration: one fixed command, never a caller
                 * span or a request. No retry and no change to vdp->status. */
                uint8_t clear[] = {AV_BUFFER_COMMAND(last, AV_BUFFER_CLEAR)};
                mos_puts((const char *)clear, sizeof clear, 0);
            } else {
                g->status = AV_RESIDENT_RELEASING;
                if (!av_resident_clear(g->vdp, last)) return failed(g, AV_RESIDENT_TRANSPORT);
            }
            --r->owned;
            r->filled = r->owned;
            if (!emergency && g->vdp->status != AV_VDP_OK)
                return failed(g, AV_RESIDENT_TRANSPORT);
            if (!all) return true;
        }
    }
    return all;
}

bool av_resident_group_clear(av_resident_group *g, unsigned id)
{
    return idle(g) && drop(g, id, false, false);
}

bool av_resident_group_release(av_resident_group *g)
{
    if (g && g->status == AV_RESIDENT_EMPTY) return true;
    if (!idle(g) || !drop(g, 0, true, false)) return false;
    g->status = AV_RESIDENT_EMPTY;
    return true;
}

bool av_resident_group_emergency(av_resident_group *g)
{
    if (!g || g->status == AV_RESIDENT_EMPTY ||
        (g->vdp->status != AV_VDP_TIMEOUT && g->vdp->status != AV_VDP_MISMATCH))
        return false;
    g->status = AV_RESIDENT_TRANSPORT;
    return drop(g, 0, true, true);
}
