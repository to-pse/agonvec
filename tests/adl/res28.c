/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../resident_group_cases.h"

_Static_assert(sizeof(av_resident_range) == 7, "ADL resident range");
_Static_assert(sizeof(av_resident_group) == 8, "ADL resident group");

void _real__mos_puts(const char *data, size_t n, char delimiter);
void _wrap__mos_puts(const char *data, size_t n, char delimiter)
{
    record(data, n, delimiter);
}

int main(void)
{
    /* Local replies and U32 clock only. Never write into MOS sysvars. */
    volatile SYSVAR *saved = sys_vars;
    sys_vars = &vars;
    const char *failure = group_cases();
    sys_vars = saved;
    _real__mos_puts("res28: ", 0, 0);
    _real__mos_puts(failure ? failure : "OK", 0, 0);
    _real__mos_puts("\r\n", 0, 0);
    return failure != NULL;
}
