/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../audio_cases.h"
#include <stdio.h>

static SYSVAR vars;
static uint8_t raw[sysvar_gp + 1];
uint8_t *mos_sysvars(void) { return raw; }
volatile SYSVAR *test_sysvars(void) { return &vars; }

void mos_puts(const char *data, size_t n, char delimiter)
{
    if (capture(data, n, delimiter)) raw[sysvar_gp] = (uint8_t)data[3];
}

int main(void)
{
    vars.vdp_pflags = 0x18;
    const char *error = audio_cases();
    if (!error && vars.vdp_pflags != 0x10) error = "foreign flag";
    printf("audio22: %s\n", error ? error : "OK");
    return error != NULL;
}
