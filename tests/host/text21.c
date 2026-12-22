/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../text21_cases.h"
#include <stdio.h>

#ifdef AGONVEC_TEXT_RESIDENT
#include <agon/mos.h>
static SYSVAR vars;
static uint8_t bytes[sysvar_gp + 1];
uint8_t *mos_sysvars(void) { return bytes; }
volatile SYSVAR *test_sysvars(void) { return &vars; }

void mos_puts(const char *data, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)data;
    if (delimiter) bad = true;
    if (n == 4 && p[2] == 0x80) {
        ++polls;
        bytes[sysvar_gp] = p[3];
    } else if (n == 3 && p[2] == 0x82) {
        ++queries;
        vars.cursorX = cursor % 80;
        vars.cursorY = cursor / 80;
        vars.vdp_pflags |= vdp_pflag_cursor;
    } else if (!capture(p, n)) bad = true;
}
#endif

int main(void)
{
    const char *error = text21_cases();
    printf("text21: %s\n", error ? error : "OK");
    return error != NULL;
}
