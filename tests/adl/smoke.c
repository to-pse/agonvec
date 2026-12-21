/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/version.h>
#include <agon/mos.h>

_Static_assert(sizeof(void *) == 3 && sizeof(int) == 3, "Expected eZ80 ADL");

int main(void)
{
#ifdef AGONVEC_DEVELOPMENT
    mos_putstring("agonvec " AGONVEC_VERSION " ADL development\r\n");
#else
    mos_putstring("agonvec " AGONVEC_VERSION " ADL release\r\n");
#endif
    return 0;
}
