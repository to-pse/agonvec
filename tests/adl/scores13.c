/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../scores_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_score_entry) == 7, "Unexpected entry size");
_Static_assert(sizeof(av_scores) == 5, "Unexpected table size");

int main(void)
{
    const char *failure = scores_cases();
    mos_putstring("scores13: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
