/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../resident_group_cases.h"
#include <stdio.h>

static uint8_t bytes[sysvar_gp + 1];
uint8_t *mos_sysvars(void) { return bytes; }
volatile SYSVAR *test_sysvars(void) { return &vars; }

void mos_puts(const char *data, size_t n, char delimiter)
{
    record(data, n, delimiter);
}

int main(void)
{
    const char *failure = group_cases();
    printf("resident_group: %s\n", failure ? failure : "OK");
    return failure != NULL;
}
