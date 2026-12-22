/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/display.h>
#include <limits.h>

_Static_assert(INT_MAX >= 131069, "Display geometry needs wide native coordinates");

bool av_display_init(av_display *display, av_aspect aspect)
{
    if (!display) return false;
    switch (aspect) {
    case AV_ASPECT_4_3:  display->wide = false; return true;
    case AV_ASPECT_16_9: display->wide = true;  return true;
    default: return false;
    }
}
