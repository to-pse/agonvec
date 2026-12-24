/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../audio_external_cases.h"

_Static_assert(sizeof(av_audio_external) == 22 && sizeof(av_audio_voice) == 5, "ADL audio");
_Static_assert(sizeof(av_vdp) == 8, "ADL transport");

uint32_t _wrap__av_vdp_now(void) { return sample(); }
void _real__mos_puts(const char *data, size_t n, char delimiter);
void _wrap__mos_puts(const char *data, size_t n, char delimiter)
{
    record(data, n, delimiter);
}

int main(void)
{
    volatile SYSVAR *saved = sys_vars;
    sys_vars = &vars;
    const char *failure = external_cases();
    sys_vars = saved;
    _real__mos_puts("audio30: ", 0, 0);
    _real__mos_puts(failure ? failure : "OK", 0, 0);
    _real__mos_puts("\r\n", 0, 0);
    return failure != NULL;
}
