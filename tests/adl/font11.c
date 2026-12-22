/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../font_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_glyph) == 3 && sizeof(av_font_point) == 2, "Unexpected glyph layout");
_Static_assert(sizeof(av_font_metrics) == 3 && sizeof(av_font_extent) == 3, "Unexpected metrics");

/* Exercise runtime index multiplication and alignment even at -Oz. */
static volatile uint8_t index_value = 254;
static volatile av_anchor alignment = AV_ANCHOR_CENTER;

int main(void)
{
    const char *failure = font_cases();
    av_font_metrics m;
    av_font_extent e;
    if (!failure && (!av_font_init(&m, 72) || !av_font_measure(&m, 255, &e) ||
                     av_font_offset(e.width, alignment) +
                     av_font_cell_x(&m, index_value) != 7850)) failure = "last cell";
    mos_putstring("font11: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
