/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_VDP_MOS_H
#define AGONVEC_TEST_VDP_MOS_H

#include <stddef.h>
#include <stdint.h>

enum { sysvar_gp = 0x37, vdp_pflag_point = 4, vdp_pflag_cursor = 1, vdp_pflag_audio = 8 };
typedef struct {
    uint32_t time;
    uint8_t vdp_pflags, cursorX, cursorY;
    uint8_t audioChannel, audioSuccess;
} SYSVAR;

volatile SYSVAR *test_sysvars(void);
#define sys_vars test_sysvars()
uint8_t *mos_sysvars(void);
void mos_puts(const char *data, size_t length, char delimiter);

#endif
