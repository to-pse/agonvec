/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE buffer_claim, buffer_probe and object_programs.inc;
 * AGONOIDS main.c relative shapes and MOVE/CALL pairs. */
#include <agonvec/resident.h>
#include "plot_internal.h"
#include "vdp_internal.h"

bool av_resident_init(av_resident *bank, av_vdp *vdp, unsigned first, unsigned count)
{
    /* CLEAR 65535 would clear every buffer. */
    if (!bank || !vdp || bank->owned || !count || count > UINT8_MAX ||
        first > UINT16_MAX - count) return false;
    bank->vdp = vdp;
    bank->first = first;
    bank->count = count;
    bank->status = AV_RESIDENT_LOADING;
    return true;
}

static bool fail(av_resident *bank, uint8_t status)
{
    bank->status = status;
    return false;
}

/* HOME, literal print (never CALL), cursor position. Even embedded VDU
 * control bytes occupy one text cell each. */
static bool probe(av_resident *bank, unsigned id, unsigned length)
{
    uint8_t print[] = {30, 23, 0, 0x9b, id, id >> 8};
    uint8_t x, y;
    return av_vdp_send(bank->vdp, print, sizeof print) &&
           av_vdp_cursor(bank->vdp, &x, &y) && x < 80 && x + 80u * y == length;
}

static bool claim(av_resident *bank, unsigned id)
{
    uint8_t create[] = {23, 0, 0xa0, id, id >> 8, 3, 1, 0};
    /* CREATE refuses even an existing empty buffer. Only a verified
     * zero-to-one transition authorizes CLEAR or replacement. */
    if (!probe(bank, id, 0) || !av_vdp_send(bank->vdp, create, sizeof create) ||
        !probe(bank, id, 1))
        return fail(bank, bank->vdp->status == AV_VDP_OK ? AV_RESIDENT_BUSY : AV_RESIDENT_TRANSPORT);
    ++bank->owned;
    return true;
}

static bool finish(av_resident *bank, unsigned id, size_t length)
{
    if (!probe(bank, id, length))
        return fail(bank, bank->vdp->status == AV_VDP_OK ? AV_RESIDENT_VERIFY : AV_RESIDENT_TRANSPORT);
    if (bank->owned == bank->count) {
        static const uint8_t home = 30;
        if (!av_vdp_send(bank->vdp, &home, 1) || !av_vdp_request(bank->vdp) ||
            !av_vdp_drain(bank->vdp)) return fail(bank, AV_RESIDENT_TRANSPORT);
        bank->status = AV_RESIDENT_READY;
    }
    return true;
}

bool av_resident_upload(av_resident *bank, const uint8_t *data, size_t length)
{
    if (bank->status != AV_RESIDENT_LOADING || !data || !length ||
        length > AV_RESIDENT_MAX_BYTES) return false;
    unsigned id = bank->first + bank->owned;
    if (!claim(bank, id)) return false;
    /* WRITE appends. Clear our marker, then send the original span once. */
    uint8_t header[] = {23, 0, 0xa0, id, id >> 8, 2,
                        23, 0, 0xa0, id, id >> 8, 0, length, length >> 8};
    if (!av_vdp_send(bank->vdp, header, sizeof header) ||
        !av_vdp_send(bank->vdp, data, length)) return fail(bank, AV_RESIDENT_TRANSPORT);
    return finish(bank, id, length);
}

bool av_resident_view(av_resident *bank, const uint16_t *ids, size_t count, size_t length)
{
    if (bank->status != AV_RESIDENT_LOADING || !ids || !count ||
        count > length || length > AV_RESIDENT_MAX_BYTES) return false;
    unsigned id = bank->first + bank->owned;
    for (size_t i = 0; i < count; ++i)
        if (ids[i] < bank->first || ids[i] >= id) return false;
    if (!claim(bank, id)) return false;
    /* COPY_REF replaces the marker. ADL stores the ID words little-endian. */
    uint8_t header[] = {23, 0, 0xa0, id, id >> 8, 0x19};
    static const uint8_t end[] = {255, 255};
    if (!av_vdp_send(bank->vdp, header, sizeof header) ||
        !av_vdp_send(bank->vdp, (const uint8_t *)ids, count * sizeof *ids) ||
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
    *p++ = 23;
    *p++ = 0;
    *p++ = 0xa0;
    *p++ = id;
    *p++ = id >> 8;
    *p++ = 1;
    w->next = p;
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
    if (bank->status == AV_RESIDENT_TRANSPORT) return false;
    if (bank->status == AV_RESIDENT_EMPTY) return true;
    av_vdp *vdp = bank->vdp;
    if (bank->status != AV_RESIDENT_READY) {
        /* A rejected probe can leave the text cursor inside foreign data. */
        static const uint8_t home = 30;
        if (!av_vdp_send(vdp, &home, 1)) return fail(bank, AV_RESIDENT_TRANSPORT);
    }
    /* Views can only refer backwards. Drop the verified prefix in reverse. */
    while (bank->owned) {
        unsigned id = bank->first + bank->owned - 1;
        uint8_t clear[] = {23, 0, 0xa0, id, id >> 8, 2};
        if (!av_vdp_send(vdp, clear, sizeof clear)) return fail(bank, AV_RESIDENT_TRANSPORT);
        --bank->owned;
    }
    if (!av_vdp_request(vdp) || !av_vdp_drain(vdp)) return fail(bank, AV_RESIDENT_TRANSPORT);
    bank->status = AV_RESIDENT_EMPTY;
    return true;
}
