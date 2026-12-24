/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../rng16_cases.h"
#include <stdio.h>

int main(void)
{
    const char *error = rng16_cases();
    printf("rng16: %s\n", error ? error : "OK");
    return error != NULL;
}
