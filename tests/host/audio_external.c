/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../audio_external_cases.h"
#include <stdio.h>

volatile SYSVAR *test_sysvars(void)
{
    ++reads;
    return &vars;
}

uint8_t *mos_sysvars(void) { return NULL; }
uint32_t __wrap_av_vdp_now(void) { return sample(); }

void mos_puts(const char *data, size_t n, char delimiter)
{
    record(data, n, delimiter);
}

int main(void)
{
    const char *failure = external_cases();
    printf("audio30: %s\n", failure ? failure : "OK");
    return failure != NULL;
}
