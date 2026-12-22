/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../text_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_text_size) == 16 && sizeof(av_text_layout) == 18, "Text setup size");
_Static_assert(sizeof(av_plot_writer) == 16, "Writer checkpoint size");

int main(void)
{
    const char *failure = text_cases();
    mos_putstring("text12: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
