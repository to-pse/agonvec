/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE buffer_claim, buffer_probe and object_programs.inc;
 * AGONOIDS main.c relative shapes and MOVE/CALL pairs. */
#include "resident_internal.h"
#include "plot_internal.h"

static bool init(av_resident *bank, av_vdp *vdp, unsigned first, unsigned count,
                 uint8_t loading)
{
    if (!bank || bank->status != AV_RESIDENT_EMPTY || !vdp || !vdp->gp ||
        vdp->status > AV_VDP_PENDING || !av_resident_range_valid(first, count)) return false;
    bank->vdp = vdp;
    bank->first = first;
    bank->count = count;
    bank->status = loading;
    return true;
}

bool av_resident_init(av_resident *bank, av_vdp *vdp, unsigned first, unsigned count)
{
    return init(bank, vdp, first, count, AV_RESIDENT_LOADING);
}

bool av_resident_init_exclusive(av_resident *bank, av_vdp *vdp, unsigned first, unsigned count)
{
    return init(bank, vdp, first, count, AV_RESIDENT_LOADING_EXCLUSIVE);
}

static bool fail(av_resident *bank, uint8_t status)
{
    bank->status = status;
    return false;
}

static bool claim(av_resident *bank, unsigned id)
{
    if (!av_resident_claim(bank->vdp, id))
        return fail(bank, bank->vdp->status == AV_VDP_OK ? AV_RESIDENT_BUSY : AV_RESIDENT_TRANSPORT);
    ++bank->owned;
    return true;
}

static bool confirm(av_resident *bank, uint8_t status)
{
    if (!av_vdp_request(bank->vdp) || !av_vdp_drain(bank->vdp))
        return fail(bank, AV_RESIDENT_TRANSPORT);
    bank->status = status;
    return true;
}

static bool finish(av_resident *bank, unsigned id, size_t length)
{
    if (bank->status == AV_RESIDENT_LOADING_EXCLUSIVE) {
        /* Count only complete header + payload submissions, not claims. */
        ++bank->owned;
    } else {
        if (!av_resident_probe(bank->vdp, id, length))
            return fail(bank, bank->vdp->status == AV_VDP_OK ? AV_RESIDENT_VERIFY : AV_RESIDENT_TRANSPORT);
        if (bank->owned == bank->count && !av_vdp_send(bank->vdp, &av_resident_home, 1))
            return fail(bank, AV_RESIDENT_TRANSPORT);
    }
    return bank->owned != bank->count || confirm(bank, AV_RESIDENT_READY);
}

bool av_resident_upload(av_resident *bank, const uint8_t *data, size_t length)
{
    if (!bank || (bank->status != AV_RESIDENT_LOADING &&
                  bank->status != AV_RESIDENT_LOADING_EXCLUSIVE) || !data || !length ||
        length > AV_RESIDENT_MAX_BYTES) return false;
    unsigned id = bank->first + bank->owned;
    if (bank->status == AV_RESIDENT_LOADING && !claim(bank, id)) return false;
    /* WRITE appends. Clear the marker or the caller's reserved ID first. */
    uint8_t header[] = {AV_BUFFER_COMMAND(id, AV_BUFFER_CLEAR),
                        AV_BUFFER_COMMAND(id, AV_BUFFER_WRITE), length, length >> 8};
    if (!av_resident_submit(bank->vdp, header, sizeof header, data, length, false))
        return fail(bank, AV_RESIDENT_TRANSPORT);
    return finish(bank, id, length);
}

bool av_resident_view(av_resident *bank, const uint16_t *ids, size_t count, size_t length)
{
    if (!bank || bank->status != AV_RESIDENT_LOADING || !ids || !count ||
        count > length || length > AV_RESIDENT_MAX_BYTES) return false;
    unsigned id = bank->first + bank->owned;
    for (size_t i = 0; i < count; ++i)
        if (!av_resident_contains(bank->first, bank->owned, ids[i])) return false;
    if (!claim(bank, id)) return false;
    /* COPY_REF replaces the marker. ADL stores the ID words little-endian. */
    uint8_t header[] = {AV_BUFFER_COMMAND(id, AV_BUFFER_COPY_REF)};
    static const uint8_t end[] = {255, 255};
    if (!av_resident_submit(bank->vdp, header, sizeof header,
                            (const uint8_t *)ids, count * sizeof *ids, false) ||
        !av_vdp_send(bank->vdp, end, sizeof end)) return fail(bank, AV_RESIDENT_TRANSPORT);
    return finish(bank, id, length);
}

/* Specialize the two hot paths: one capacity check, no nested calls. */
static inline __attribute__((always_inline))
bool append(av_plot_writer *w, const av_resident *bank, unsigned id,
            bool move, int x, int y)
{
    if (bank->status != AV_RESIDENT_READY || id - bank->first >= bank->count ||
        (size_t)(w->end - w->next) < (move ? 12u : 6u)) return false;
    uint8_t *p = w->next;
    if (move) p = av_plot_pack(p, 4, x, y);
    w->next = av_plot_pack_call(p, id);
    av_plot_invalidate(w);
    return true;
}

bool av_resident_call(av_plot_writer *w, const av_resident *bank, unsigned id)
{
    return append(w, bank, id, false, 0, 0);
}

bool av_resident_at(av_plot_writer *w, const av_resident *bank, unsigned id, int x, int y)
{
    return append(w, bank, id, true, x, y);
}

bool av_resident_release(av_resident *bank)
{
    if (!bank || bank->status == AV_RESIDENT_TRANSPORT ||
        bank->status == AV_RESIDENT_RELEASING) return false;
    if (bank->status == AV_RESIDENT_EMPTY) return true;
    av_vdp *vdp = bank->vdp;
    bool restore = bank->status != AV_RESIDENT_READY &&
                   bank->status != AV_RESIDENT_LOADING_EXCLUSIVE;
    bank->status = AV_RESIDENT_RELEASING;
    /* Even an untouched exclusive bank must drain before requesting GP.
     * Only an unfinished checked probe can need cursor restoration. */
    if (!av_vdp_drain(vdp) || (restore && !av_vdp_send(vdp, &av_resident_home, 1)))
        return fail(bank, AV_RESIDENT_TRANSPORT);
    /* Views can only refer backwards. Drop the owned prefix in reverse. */
    while (bank->owned) {
        unsigned id = bank->first + bank->owned - 1;
        if (!av_resident_clear(vdp, id)) return fail(bank, AV_RESIDENT_TRANSPORT);
        --bank->owned;
    }
    return confirm(bank, AV_RESIDENT_EMPTY);
}
