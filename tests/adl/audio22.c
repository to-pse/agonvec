/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../audio_cases.h"

_Static_assert(sizeof(av_audio) == 17 && sizeof(av_audio_voice) == 5, "ADL audio state");

/* Live MOS GP, test-only injection of missing audio replies. */
void _real__mos_puts(const char *data, size_t n, char delimiter);
void _wrap__mos_puts(const char *data, size_t n, char delimiter)
{
    if (capture(data, n, delimiter)) _real__mos_puts(data, n, delimiter);
}

int main(void)
{
    const char *error = audio_cases();
    mos_putstring("audio22: ");
    mos_putstring(error ? error : "OK");
    mos_putstring("\r\n");
    return error != NULL;
}
