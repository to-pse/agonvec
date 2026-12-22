/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../resident_cases.h"
#include <agon/mos.h>
#include <stdio.h>

static SYSVAR vars;
static uint8_t bytes[sysvar_gp + 1];
static bool silent, mismatch;

uint8_t *mos_sysvars(void) { return bytes; }
volatile SYSVAR *test_sysvars(void) { return &vars; }

void mos_puts(const char *data, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)data;
    if (delimiter) bad = true;
    if (n == 4 && !memcmp(p, "\027\000\200", 3)) {
        ++polls;
        bytes[sysvar_gp] = p[3] + mismatch;
    } else if (n == 3 && !memcmp(p, "\027\000\202", 3)) {
        if (vars.vdp_pflags != 0x10) bad = true;
        if (silent) return;
        vars.cursorX = cursor % 80;
        vars.cursorY = cursor / 80;
        vars.vdp_pflags |= vdp_pflag_cursor;
    } else if (!record(p, n)) bad = true;
}

int main(void)
{
    av_vdp v;
    av_vdp_init(&v);
    vars.vdp_pflags = 0x11;
    const char *failure = resident_cases(&v);
    if (failure) {
        fprintf(stderr, "resident: %s\n", failure);
        return 1;
    }
    av_resident bank = {0};
    uint8_t data[84] = {0};
    reset_slots();
    silent = true;
    if (!av_resident_init(&bank, &v, BASE, 1) || av_resident_upload(&bank, data, sizeof data) ||
        v.status != AV_VDP_TIMEOUT || bank.status != AV_RESIDENT_TRANSPORT ||
        bank.owned || clears || writes != 1 || bad) return 1;
    av_vdp_init(&v);
    reset_slots();
    silent = false;
    mismatch = true;
    original = data;
    if (!av_resident_init(&bank, &v, BASE, 1) || av_resident_upload(&bank, data, sizeof data) ||
        v.status != AV_VDP_MISMATCH || bank.status != AV_RESIDENT_TRANSPORT ||
        bank.owned != 1 || av_resident_release(&bank) || clears || bad) return 1;
    puts("resident: OK");
    return 0;
}
