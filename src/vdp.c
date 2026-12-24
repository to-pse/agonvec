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
static const uint8_t point[] = {23, 0, 0xca, 23, 0, 0x84, 0, 0, 0, 0};

enum { LIMIT = 120, BATCHES = 8192 };

uint32_t av_vdp_now(void)
{
#ifdef __ez80__
    /* Timestamp at the single low-word load. Use the high byte on the
     * side that cannot straddle a carry, even if interrupted by VBlank.
     * The reads must be less than 65536 ticks apart. */
    typedef av_tick __attribute__((may_alias)) low_word;
    const volatile uint32_t *time = &sys_vars->time;
    const volatile uint8_t *high = (const volatile uint8_t *)time + 3;
    uint8_t upper = *high;
    /* Keep assembly of the little-endian result in byte/word accesses;
     * agondev otherwise pulls in a 32-bit shift by 24 and an add. */
    volatile union {
        uint32_t tick;
        struct { av_tick low; uint8_t high; } word;
        uint8_t byte[4];
    } sample;
    sample.word.low = *(const volatile low_word *)time;
    sample.word.high = sample.byte[2] ? upper : *high;
    return sample.tick;
#else
    return sys_vars->time;
#endif
}

void av_vdp_init(av_vdp *vdp)
{
    /* sysvar_gp lies outside the SDK's SYSVAR structure. MOS owns it. */
    vdp->gp = mos_sysvars() + sysvar_gp;
    vdp->last = *vdp->gp;
    vdp->status = AV_VDP_OK;
}

/* Specialize the two timestamp sources at compile time. In particular,
 * the ordinary path needs neither U32 arithmetic nor a timing object. */
static inline __attribute__((always_inline))
bool request_gp(av_vdp *vdp, bool measured, av_tick start)
{
    if (vdp->status != AV_VDP_OK) return false;
    if (*vdp->gp != vdp->last) {
        vdp->status = AV_VDP_MISMATCH;
        return false;
    }
    uint8_t request[] = {23, 0, 0x80, (uint8_t)(vdp->last + 1)};
    vdp->start = measured ? start : av_mos_now();
    vdp->status = AV_VDP_PENDING;
    mos_puts((const char *)request, sizeof request, 0);
    return true;
}

bool av_vdp_request(av_vdp *vdp)
{
    return request_gp(vdp, false, 0);
}

bool av_vdp_request_measured(av_vdp *vdp, const av_vdp_fence *fence)
{
    return request_gp(vdp, true, fence->start & AV_TICK_MAX);
}

static __attribute__((noinline)) bool measured_expired(av_vdp_fence *fence, uint32_t now)
{
    fence->end = now;
    return now - fence->start >= LIMIT;
}

static inline __attribute__((always_inline))
bool sample_expired(const av_tick *start, av_vdp_fence *fence)
{
    return start ? av_expired(av_mos_now(), *start, LIMIT)
                 : measured_expired(fence, av_vdp_now());
}

/* Sample time once per 256 unsuccessful reads and on the observed change.
 * The batch limit also applies when MOS receives no more VBlanks.
 * Derive the first probe from the loop counters, never a second read. */
static inline __attribute__((always_inline))
uint8_t poll_change(const volatile uint8_t *address, uint8_t mask,
                    uint8_t before, uint8_t expected, const av_tick *start,
                    av_vdp_fence *fence, const uint32_t *gate, bool *first)
{
    if (gate && measured_expired(fence, *gate)) return AV_VDP_TIMEOUT;
    for (unsigned batches = BATCHES; batches; --batches) {
        uint8_t i = 0;
        do {
            uint8_t value = *address & mask;
            if (value != before) {
                if (first) {
                    *first = batches == BATCHES && !i;
                    if (*first && gate && value == expected) return AV_VDP_OK;
                }
                if (sample_expired(start, fence)) return AV_VDP_TIMEOUT;
                return value == expected ? AV_VDP_OK : AV_VDP_MISMATCH;
            }
        } while (++i);
        if (sample_expired(start, fence)) break;
    }
    return AV_VDP_TIMEOUT;
}

static uint8_t wait_change(const volatile uint8_t *address, uint8_t mask,
                           uint8_t before, uint8_t expected, av_tick start)
{
    return poll_change(address, mask, before, expected, &start, NULL, NULL, NULL);
}

static uint8_t wait_measured(const volatile uint8_t *address, uint8_t mask,
                             uint8_t before, uint8_t expected, av_vdp_fence *fence,
                             const uint32_t *gate, bool *first)
{
    return poll_change(address, mask, before, expected, NULL, fence, gate, first);
}

static inline void finish_gp(av_vdp *vdp, uint8_t next, uint8_t status)
{
    vdp->status = status;
    if (status == AV_VDP_OK) vdp->last = next;
}

bool av_vdp_drain(av_vdp *vdp)
{
    if (vdp->status == AV_VDP_PENDING) {
        uint8_t next = vdp->last + 1;
        finish_gp(vdp, next, wait_change(vdp->gp, UINT8_MAX, vdp->last, next, vdp->start));
    }
    return vdp->status == AV_VDP_OK;
}

uint8_t av_vdp_drain_measured(av_vdp *vdp, av_vdp_fence *fence,
                              const uint32_t *gate)
{
    if (vdp->status == AV_VDP_OK) return AV_VDP_IDLE;
    if (vdp->status != AV_VDP_PENDING) return AV_VDP_ERROR;
    uint8_t next = vdp->last + 1;
    bool first;
    finish_gp(vdp, next, wait_measured(vdp->gp, UINT8_MAX, vdp->last, next,
                                       fence, gate, &first));
    if (vdp->status != AV_VDP_OK) return AV_VDP_ERROR;
    return first ? AV_VDP_READY : AV_VDP_BLOCKED;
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
    if (!av_vdp_drain(vdp)) return false;
    /* The SDK's wait=true clears all flags and spins without a limit. */
    sys_vars->vdp_pflags &= ~vdp_pflag_point;
    av_tick start = av_mos_now();
    unsigned skip = flush ? 0 : 3;
    mos_puts((const char *)point + skip, sizeof point - skip, 0);
    vdp->status = wait_change(&sys_vars->vdp_pflags, vdp_pflag_point, 0,
                              vdp_pflag_point, start);
    return vdp->status == AV_VDP_OK;
}

bool av_vdp_pixel_measured(av_vdp *vdp, bool flush, av_vdp_fence *fence)
{
    if (vdp->status != AV_VDP_OK) return false;
    if (flush) mos_puts((const char *)point, 3, 0);
    sys_vars->vdp_pflags &= ~vdp_pflag_point;
    mos_puts((const char *)point + 3, sizeof point - 3, 0);
    vdp->status = wait_measured(&sys_vars->vdp_pflags, vdp_pflag_point, 0,
                                vdp_pflag_point, fence, NULL, NULL);
    return vdp->status == AV_VDP_OK;
}

#ifdef AGONVEC_RESIDENT
bool av_vdp_cursor(av_vdp *vdp, uint8_t *x, uint8_t *y)
{
    static const uint8_t query[] = {23, 0, 0x82};
    /* The preceding literal print already established an idle channel. */
    if (vdp->status != AV_VDP_OK) return false;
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

static const uint8_t enter[] = {22, 129, 23, 0, 0xc0, 0, 23, 1, 0};
static const uint8_t leave[] = {22, 0, 23, 1, 1};

bool av_vdp_enter(av_vdp *vdp)
{
    return av_vdp_send(vdp, enter, sizeof enter);
}

bool av_vdp_leave(av_vdp *vdp)
{
    bool ok = av_vdp_drain(vdp);
    mos_puts((const char *)leave, sizeof leave, 0);
    return ok;
}

bool av_vdp_enter_split(av_vdp *vdp, uint8_t mode)
{
    if (vdp->status != AV_VDP_OK) return false;
    uint8_t select[] = {22, mode};
    mos_puts((const char *)select, sizeof select, 0);
    mos_puts((const char *)enter + 2, 4, 0);
    mos_puts((const char *)enter + 6, 3, 0);
    return true;
}

bool av_vdp_leave_split(av_vdp *vdp, uint8_t mode)
{
    if (vdp->status == AV_VDP_PENDING) return false;
    uint8_t select[] = {22, mode};
    mos_puts((const char *)select, sizeof select, 0);
    mos_puts((const char *)leave + 2, 3, 0);
    return vdp->status == AV_VDP_OK;
}
