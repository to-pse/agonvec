/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_MOS_LOOKUP_H
#define AGONVEC_MOS_LOOKUP_H

#include <stdint.h>

/* MOS C ABI. The return status of the lookup is independent of the address. */
typedef int (*av_mos_readvar)(char *name, void *value, char **actual,
                              int *length, uint8_t *type);
uint8_t av_mos_lookup_readvar(av_mos_readvar *entry);

#endif
