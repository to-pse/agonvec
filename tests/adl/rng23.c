/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../rng_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_rng) == 4 && offsetof(av_rng, y) == 2, "ADL RNG layout");

int main(void)
{
    const char *error = rng_cases();
    mos_putstring("rng23: ");
    mos_putstring(error ? error : "OK");
    mos_putstring("\r\n");
    return error != NULL;
}
