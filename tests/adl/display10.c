/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../display_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_display) == 1, "Unexpected ADL profile layout");

/* Force runtime inputs even for the largest constant sums in the fixtures. */
static volatile int low = -32768, high = 32767, extent = 65535;

int main(void)
{
    const char *failure = display_cases();
    av_display normal, wide;
    int right = av_display_anchor(high, extent, AV_ANCHOR_END);
    if (!failure && (!av_display_init(&normal, AV_ASPECT_4_3) ||
                     !av_display_init(&wide, AV_ASPECT_16_9) ||
                     av_display_dx(&wide, low) != -24576 ||
                     av_display_x(&normal, low, low) != -65536 ||
                     av_display_x(&normal, right, high) != 131069 ||
                     av_display_y(right, low) != 65534)) failure = "wide sums";
    mos_putstring("display10: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
