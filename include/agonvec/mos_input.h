/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_MOS_INPUT_H
#define AGONVEC_MOS_INPUT_H

#include <agonvec/input.h>
#include <agon/joystick.h>
#include <agon/mos.h>

/* Call once, then retain the live MOS bitmap pointer, not a copy. */
static inline const volatile uint8_t *av_mos_input_init(void)
{
    resetJoysticks();
    return mos_getkbmap();
}

static inline void av_mos_input_read(av_input_sample *out, const volatile uint8_t *map)
{
    av_input_read(out, map, getJoystickButtons());
}

#endif
