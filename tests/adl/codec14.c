/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../scorecodec_cases.h"
#include <agon/mos.h>

int main(void)
{
    const char *failure = scorecodec_cases();
    mos_putstring("codec14: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
