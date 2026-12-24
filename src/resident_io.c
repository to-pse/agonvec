/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE buffer_claim and buffer_probe. */
#include "resident_internal.h"
#include "vdp_internal.h"

const uint8_t av_resident_home = 30;

/* HOME, literal print (never CALL), cursor position. Even embedded VDU
 * control bytes occupy one text cell each. */
bool av_resident_probe(av_vdp *vdp, unsigned id, unsigned length)
{
    uint8_t print[] = {30, 23, 0, 0x9b, id, id >> 8};
    uint8_t x, y;
    return av_vdp_send(vdp, print, sizeof print) &&
           av_vdp_cursor(vdp, &x, &y) && x < 80 && x + 80u * y == length;
}

bool av_resident_claim(av_vdp *vdp, unsigned id)
{
    uint8_t create[] = {AV_BUFFER_COMMAND(id, AV_BUFFER_CREATE), 1, 0};
    /* CREATE refuses even an existing empty buffer. Only a verified
     * zero-to-one transition authorizes CLEAR or replacement. */
    return av_resident_probe(vdp, id, 0) && av_vdp_send(vdp, create, sizeof create) &&
           vdp->status == AV_VDP_OK && av_resident_probe(vdp, id, 1);
}
