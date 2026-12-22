/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../resident_cases.h"
#include <agon/mos.h>

_Static_assert(sizeof(av_resident) == 9, "ADL resident bank");

/* Fab CLI answers real GP requests but has no VDP buffers or cursor
 * replies. Wrap only this binary's writes and cursor query at link time. */
void _real__mos_puts(const char *data, size_t n, char delimiter);
void _wrap__mos_puts(const char *data, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)data;
    if (delimiter) bad = true;
    if (n == 4 && p[0] == 23 && !p[1] && p[2] == 0x80) {
        ++polls;
        _real__mos_puts(data, n, delimiter);
    } else if (!record(p, n)) bad = true;
}

bool _wrap__av_vdp_cursor(av_vdp *v, uint8_t *x, uint8_t *y)
{
    *x = cursor % 80;
    *y = cursor / 80;
    return v->status == AV_VDP_OK;
}

int main(void)
{
    av_vdp v;
    av_vdp_init(&v);
    const char *failure = resident_cases(&v);
    _real__mos_puts("res20: ", 0, 0);
    _real__mos_puts(failure ? failure : "OK", 0, 0);
    _real__mos_puts("\r\n", 0, 0);
    return failure != NULL;
}
