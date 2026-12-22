/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../scoreedit_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_scoreedit) == 20, "ADL editor state");

int main(void)
{
    const char *failure = scoreedit_cases();
#ifdef TEST_SCOREEDIT_VIEW
    if (!failure) failure = scoreedit_view_cases(AV_ASPECT_4_3);
    if (!failure) failure = scoreedit_view_cases(AV_ASPECT_16_9);
#endif
    mos_putstring("edit18: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
