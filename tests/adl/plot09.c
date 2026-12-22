/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../plot_cases.h"
#include <agon/mos.h>

int main(void)
{
    const char *failure = plot_cases();
    mos_putstring("plot09: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
