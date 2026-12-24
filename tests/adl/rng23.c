/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agon/mos.h>
#ifdef TEST_RNG
#include "../rng_cases.h"
_Static_assert(sizeof(av_rng) == 4 && offsetof(av_rng, y) == 2, "ADL RNG layout");
#endif
#ifdef TEST_RNG16
#include "../rng16_cases.h"
#endif

int main(void)
{
    const char *error = NULL;
#ifdef TEST_RNG
    error = rng_cases();
#endif
#ifdef TEST_RNG16
    if (!error) error = rng16_cases();
#endif
    mos_putstring("rng23: ");
    mos_putstring(error ? error : "OK");
    mos_putstring("\r\n");
    return error != NULL;
}
