/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_MOS_CLOCK_H
#define AGONVEC_MOS_CLOCK_H

#include <agonvec/clock.h>
#include <agon/mos.h>

/* agondev ADL, little endian. One volatile 24-bit load from the low word
 * avoids combining reads across a VBlank carry into the fourth byte. */
static inline av_tick av_mos_now(void)
{
    typedef av_tick __attribute__((may_alias)) low_word;
    return *(const volatile low_word *)&sys_vars->time;
}

#endif
