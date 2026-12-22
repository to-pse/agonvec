/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Ordered submission and fences from AGONZONE main.c/plot.inc and
 * AGONOIDS main.c. */
#include <agonvec/vdp.h>
#include <agonvec/mos_clock.h>
#include <agon/mos.h>
#if defined(AGONVEC_RESIDENT) || defined(AGONVEC_AUDIO)
#include "vdp_internal.h"
#endif

const uint8_t av_vdp_swap[3] = {23, 0, 0xc3};

void av_vdp_init(av_vdp *vdp)
{
    /* sysvar_gp lies outside the SDK's SYSVAR structure. MOS owns it. */
    vdp->gp = mos_sysvars() + sysvar_gp;
    vdp->last = *vdp->gp;
    vdp->status = AV_VDP_OK;
}

bool av_vdp_request(av_vdp *vdp)
{
    if (vdp->status != AV_VDP_OK) return false;
    if (*vdp->gp != vdp->last) {
        vdp->status = AV_VDP_MISMATCH;
        return false;
    }
    uint8_t request[] = {23, 0, 0x80, (uint8_t)(vdp->last + 1)};
    vdp->start = av_mos_now();
    vdp->status = AV_VDP_PENDING;
    mos_puts((const char *)request, sizeof request, 0);
    return true;
}

/* Sample time once per 256 unsuccessful reads and on the observed change.
 * The batch limit also applies when MOS receives no more VBlanks. */
static uint8_t wait_change(const volatile uint8_t *address, uint8_t mask,
                           uint8_t before, uint8_t expected, av_tick start)
{
    for (unsigned batches = 8192; batches; --batches) {
        uint8_t i = 0;
        do {
            uint8_t value = *address & mask;
            if (value != before) {
                if (av_expired(av_mos_now(), start, 120)) return AV_VDP_TIMEOUT;
                return value == expected ? AV_VDP_OK : AV_VDP_MISMATCH;
            }
        } while (++i);
        if (av_expired(av_mos_now(), start, 120)) break;
    }
    return AV_VDP_TIMEOUT;
}

bool av_vdp_drain(av_vdp *vdp)
{
    if (vdp->status == AV_VDP_PENDING) {
        uint8_t next = vdp->last + 1;
        vdp->status = wait_change(vdp->gp, UINT8_MAX, vdp->last, next, vdp->start);
        if (vdp->status == AV_VDP_OK) vdp->last = next;
    }
    return vdp->status == AV_VDP_OK;
}

bool av_vdp_send(av_vdp *vdp, const uint8_t *data, size_t length)
{
    /* MOS 3.0.2 RST 18h tests only B|C. Zero selects delimiter mode. */
    if (!vdp || !data || !length || length > UINT16_MAX) return false;
    if (vdp->status != AV_VDP_OK && !av_vdp_drain(vdp)) return false;
    mos_puts((const char *)data, length, 0);
    return true;
}

bool av_vdp_pixel(av_vdp *vdp, bool flush)
{
    static const uint8_t fence[] = {23, 0, 0xca, 23, 0, 0x84, 0, 0, 0, 0};
    if (!av_vdp_drain(vdp)) return false;
    /* The SDK's wait=true clears all flags and spins without a limit. */
    sys_vars->vdp_pflags &= ~vdp_pflag_point;
    av_tick start = av_mos_now();
    unsigned skip = flush ? 0 : 3;
    mos_puts((const char *)fence + skip, sizeof fence - skip, 0);
    vdp->status = wait_change(&sys_vars->vdp_pflags, vdp_pflag_point, 0,
                              vdp_pflag_point, start);
    return vdp->status == AV_VDP_OK;
}

#ifdef AGONVEC_RESIDENT
bool av_vdp_cursor(av_vdp *vdp, uint8_t *x, uint8_t *y)
{
    static const uint8_t query[] = {23, 0, 0x82};
    if (!av_vdp_drain(vdp)) return false;
    sys_vars->vdp_pflags &= ~vdp_pflag_cursor;
    av_tick start = av_mos_now();
    mos_puts((const char *)query, sizeof query, 0);
    vdp->status = wait_change(&sys_vars->vdp_pflags, vdp_pflag_cursor, 0,
                              vdp_pflag_cursor, start);
    if (vdp->status != AV_VDP_OK) return false;
    *x = sys_vars->cursorX;
    *y = sys_vars->cursorY;
    return true;
}
#endif

#ifdef AGONVEC_AUDIO
bool av_vdp_audio_request(av_vdp *vdp, const uint8_t *packet, size_t length)
{
    if (!av_vdp_drain(vdp)) return false;
    sys_vars->vdp_pflags &= ~vdp_pflag_audio;
    av_tick start = av_mos_now();
    mos_puts((const char *)packet, length, 0);
    vdp->status = wait_change(&sys_vars->vdp_pflags, vdp_pflag_audio, 0,
                              vdp_pflag_audio, start);
    if (vdp->status != AV_VDP_OK) return false;
    if (sys_vars->audioChannel != packet[3]) {
        vdp->status = AV_VDP_MISMATCH;
        return false;
    }
    return sys_vars->audioSuccess == 1;
}

/* Like mode restoration, emergency silence must work after a lost GP.
 * Never retry the failed block or start another sound. */
void av_vdp_audio_idle(uint8_t channel)
{
    uint8_t idle[] = {23, 0, 0x85, channel, 9};
    mos_puts((const char *)idle, sizeof idle, 0);
}
#endif

bool av_vdp_enter(av_vdp *vdp)
{
    static const uint8_t enter[] = {22, 129, 23, 0, 0xc0, 0, 23, 1, 0};
    return av_vdp_send(vdp, enter, sizeof enter);
}

bool av_vdp_leave(av_vdp *vdp)
{
    static const uint8_t leave[] = {22, 0, 23, 1, 1};
    bool ok = av_vdp_drain(vdp);
    mos_puts((const char *)leave, sizeof leave, 0);
    return ok;
}
