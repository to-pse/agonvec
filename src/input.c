/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Button layout from AGONZONE input.inc and AGONOIDS main.c.
 * Portable reference for input_adl.asm. */
#include <agonvec/input.h>

/* Port 2 occupies the even bits; port 1 uses the adjacent odd bits. */
static uint8_t buttons(uint8_t directions, uint8_t fire)
{
    return (directions & 1) | ((directions & 4) >> 1) |
           ((directions & 16) >> 2) | ((directions & 64) >> 3) |
           (fire & 16) | ((fire & 64) >> 1);
}

void av_input_read(av_input_sample *out, const volatile uint8_t *map, uint16_t raw)
{
    uint8_t directions = ~raw, fire = ~(raw >> 8);
    out->joy1 = buttons(directions >> 1, fire >> 1);
    out->joy2 = buttons(directions, fire);
    out->keys = ((map[7] & 2) >> 1) | (map[5] & 2) |
                ((map[3] & 2) << 1) | ((map[15] & 2) << 2) |
                ((map[12] & 4) << 2);
}
