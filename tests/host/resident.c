/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../resident_cases.h"
#include <agon/mos.h>
#include <stdio.h>

static SYSVAR vars;
static uint8_t bytes[sysvar_gp + 1];
static bool silent, mismatch;
static av_vdp *interrupt_write;

uint8_t *mos_sysvars(void) { return bytes; }
volatile SYSVAR *test_sysvars(void) { return &vars; }

void mos_puts(const char *data, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)data;
    if (delimiter) bad = true;
    if (n == 4 && !memcmp(p, "\027\000\200", 3)) {
        ++polls;
        if (!silent) bytes[sysvar_gp] = p[3] + mismatch;
    } else if (n == 3 && !memcmp(p, "\027\000\202", 3)) {
        if (vars.vdp_pflags != 0x10) bad = true;
        if (silent) return;
        vars.cursorX = cursor % 80;
        vars.cursorY = cursor / 80;
        vars.vdp_pflags |= vdp_pflag_cursor;
    } else if (!record(p, n)) bad = true;
    else if (interrupt_write && payload) interrupt_write->status = AV_VDP_TIMEOUT;
}

static bool gp_failure(bool release, bool timeout)
{
    av_vdp v;
    av_vdp_init(&v);
    av_resident bank = {0}, fresh = {0}, partial = {0};
    uint8_t data[6] = {25};
    reset_slots();
    exclusive = true;
    original = data;
    silent = mismatch = false;
    if (!av_resident_init_exclusive(&partial, &v, BASE + 1, 2) ||
        !av_resident_upload(&partial, data, sizeof data) ||
        !av_resident_init_exclusive(&bank, &v, BASE, 1)) return false;
    if (release && !av_resident_upload(&bank, data, sizeof data)) return false;
    silent = timeout;
    mismatch = !timeout;
    if (release ? av_resident_release(&bank) : av_resident_upload(&bank, data, sizeof data))
        return false;
    av_vdp healthy;
    av_vdp_init(&healthy);
    return v.status == (timeout ? AV_VDP_TIMEOUT : AV_VDP_MISMATCH) &&
           bank.status == AV_RESIDENT_TRANSPORT && bank.owned == !release &&
           !av_resident_release(&bank) && !av_resident_upload(&bank, data, sizeof data) &&
           !av_resident_init(&bank, &healthy, BASE, 1) &&
           !av_resident_init_exclusive(&bank, &healthy, BASE, 1) &&
           !av_resident_init_exclusive(&fresh, &v, BASE, 1) &&
           !av_resident_release(&partial) && partial.status == AV_RESIDENT_TRANSPORT &&
           partial.owned == 1 && length[1] == 6 &&
           clears == release && polls == 1u + release && writes == 4u + release && !bad;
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
    if (av_resident_init(&bank, &v, BASE, 1)) return 1;
    bank = (av_resident){0}; /* Independent fixture after the simulated timeout. */
    reset_slots();
    silent = false;
    mismatch = true;
    original = data;
    if (!av_resident_init(&bank, &v, BASE, 1) || av_resident_upload(&bank, data, sizeof data) ||
        v.status != AV_VDP_MISMATCH || bank.status != AV_RESIDENT_TRANSPORT ||
        bank.owned != 1 || av_resident_release(&bank) || clears || bad) return 1;
    if (!gp_failure(false, true) || !gp_failure(false, false) ||
        !gp_failure(true, true) || !gp_failure(true, false)) return 1;
    reset_slots();
    exclusive = true;
    silent = mismatch = false;
    av_vdp_init(&v);
    bank = (av_resident){0};
    original = data;
    if (!av_resident_init_exclusive(&bank, &v, BASE, 2) ||
        !av_resident_upload(&bank, data, sizeof data)) return 1;
    interrupt_write = &v;
    if (av_resident_upload(&bank, data, sizeof data) || bank.status != AV_RESIDENT_TRANSPORT ||
        bank.owned != 1 || av_resident_release(&bank) || clears || writes != 3 || polls || bad)
        return 1;
    puts("resident: OK");
    return 0;
}
