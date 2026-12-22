/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../text21_cases.h"
#include <agon/mos.h>

#ifdef AGONVEC_TEXT_RESIDENT
_Static_assert(sizeof(av_text_field) == 25, "ADL resident field");
void _real__mos_puts(const char *data, size_t n, char delimiter);
#define console_puts _real__mos_puts
void _wrap__mos_puts(const char *data, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)data;
    if (delimiter) bad = true;
    if (n == 4 && p[2] == 0x80) {
        ++polls;
        _real__mos_puts(data, n, delimiter);
    } else if (!capture(p, n)) bad = true;
}

bool _wrap__av_vdp_cursor(av_vdp *v, uint8_t *x, uint8_t *y)
{
    ++queries;
    *x = cursor % 80;
    *y = cursor / 80;
    return v->status == AV_VDP_OK;
}
#else
_Static_assert(sizeof(av_text_field) == 16, "ADL direct field");
#define console_puts mos_puts
#endif

int main(void)
{
    const char *error = text21_cases();
    console_puts("text21: ", 0, 0);
    console_puts(error ? error : "OK", 0, 0);
    console_puts("\r\n", 0, 0);
    return error != NULL;
}
