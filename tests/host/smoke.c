/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/version.h>
#include <stdio.h>

int main(void)
{
#ifdef AGONDEV
#error Unexpected ADL target
#endif
#ifdef AGONVEC_DEVELOPMENT
    return puts("agonvec " AGONVEC_VERSION " host development") < 0;
#else
    return puts("agonvec " AGONVEC_VERSION " host release") < 0;
#endif
}
