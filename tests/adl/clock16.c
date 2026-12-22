/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/mos_clock.h>
#ifdef TEST_CLOCK
#include "../clock_cases.h"
_Static_assert(sizeof(av_clock) == 8, "ADL clock size");
#endif
#ifdef TEST_STATS
#include "../stats_cases.h"
_Static_assert(sizeof(av_stats) == 11 && sizeof(av_stats_window) == 14, "ADL stats sizes");
#endif
_Static_assert(sizeof(av_tick) == 3, "ADL tick size");

/* Bracket the single-load sample with the low words of the SDK reader.
 * Bound polling even if a platform supplies no VBlank interrupts. */
static const char *live(void)
{
    av_tick previous = av_mos_now();
    uint8_t changes = 0;
    bool repeated = false, pair = false;
    for (unsigned left = 500000; left; --left) {
        av_tick before = getsysvar_time();
        av_tick now = av_mos_now();
        av_tick after = getsysvar_time();
        av_tick delta = av_elapsed(now, previous);
        if (av_elapsed(now, before) > av_elapsed(after, before) ||
            delta > 120 || (delta & 1)) return "inconsistent";
        previous = now;
        if (!delta) repeated = true;
        else {
            if (delta == 2) pair = true;
            if (++changes == 8) return repeated && pair ? NULL : "resolution";
        }
    }
    return "stalled";
}

int main(void)
{
    const char *failure = live();
#ifdef TEST_CLOCK
    if (!failure) failure = clock_cases();
#endif
#ifdef TEST_STATS
    if (!failure) failure = stats_cases();
#endif
    mos_putstring("clock16: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
