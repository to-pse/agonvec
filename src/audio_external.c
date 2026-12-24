/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Externally scheduled audio from AGONZONE vdp_audio.inc and sound.inc. */
#include <agonvec/audio_external.h>
#include <agon/mos.h>
#include "audio_internal.h"

/* The audio deadline starts after the write. Unlike a GP, a successful
 * probe needs no end timestamp. A missing reply poisons only this owner. */
static bool exchange(av_audio_external *x, const uint8_t *p, size_t n, uint8_t flag,
                     bool setup)
{
    av_audio *a = &x->state;
    if (a->vdp->status != AV_VDP_OK) return false;
    if (setup) {
        size_t total = x->setup_bytes + n;
        if (total < n) return false;
        x->setup_bytes = total;
    }
    sys_vars->vdp_pflags &= ~flag;
    mos_puts((const char *)p, n, 0);
    uint32_t start = av_vdp_now();
    for (unsigned groups = 8192; groups; --groups) {
        uint8_t i = 0;
        do {
            if (sys_vars->vdp_pflags & flag) {
                if (flag == vdp_pflag_cursor) return true;
                if (sys_vars->audioChannel != p[3]) {
                    a->status = AV_AUDIO_MISMATCH;
                    return false;
                }
                x->reply = sys_vars->audioSuccess;
                return true;
            }
        } while (++i);
        if (av_vdp_now() - start >= 60) break;
    }
    a->status = AV_AUDIO_TIMEOUT;
    return false;
}

static bool request(av_audio *a, const uint8_t *p, size_t n)
{
    /* state is the initial member of every external owner. */
    av_audio_external *x = (av_audio_external *)a;
    if (!exchange(x, p, n, vdp_pflag_audio, true)) return false;
    if (x->reply == 1) return true;
    a->status = AV_AUDIO_REJECTED;
    return false;
}

bool av_audio_external_init(av_audio_external *x, av_vdp *vdp,
                            av_audio_voice *voices, size_t count,
                            uint8_t *wire, size_t capacity)
{
    if (!x || !vdp || vdp->status != AV_VDP_OK || count > AV_AUDIO_CHANNELS ||
        capacity < 5 * count || !bind_plan(&x->state, vdp, voices, count, wire, capacity))
        return false;
    x->setup_bytes = 0;
    x->needs_barrier = false;
    return setup(&x->state, voices, count);
}

bool av_audio_external_config(av_audio_external *x, const uint8_t *p, size_t n)
{
    return configure(&x->state, p, n);
}

static bool make_room(av_audio *a)
{
    (void)a;
    return false;
}

static bool append_note(av_audio_external *x, unsigned slot, unsigned volume,
                        unsigned frequency, unsigned ms, bool idle)
{
    av_audio_voice *v = voice(&x->state, slot);
    return v && valid_note(volume, frequency, ms) &&
           play(&x->state, v, volume, frequency, ms, idle);
}

bool av_audio_external_play(av_audio_external *x, unsigned slot, unsigned volume,
                            unsigned frequency, unsigned ms)
{
    return append_note(x, slot, volume, frequency, ms, false);
}

bool av_audio_external_retrigger(av_audio_external *x, unsigned slot, unsigned volume,
                                 unsigned frequency, unsigned ms)
{
    return append_note(x, slot, volume, frequency, ms, true);
}

bool av_audio_external_frequency(av_audio_external *x, unsigned slot, unsigned frequency)
{
    return tune(&x->state, slot, frequency);
}

bool av_audio_external_volume(av_audio_external *x, unsigned slot, unsigned volume)
{
    return level(&x->state, slot, volume);
}

bool av_audio_external_idle(av_audio_external *x, unsigned slot)
{
    av_audio_voice *v = voice(&x->state, slot);
    if (!v) return false;
    uint8_t *p = reserve(&x->state, 5);
    if (!p) return false;
    head(p, v->channel, 9);
    v->level = 0;
    return true;
}

/* Sort just the channel bytes in the reserved block. Plans retain their
 * slot order. An ascending plan takes one pass. */
static void idle_block(av_audio *a, uint8_t *p)
{
    uint8_t *first = p;
    for (unsigned i = 0; i < a->owned; ++i) {
        av_audio_voice *v = a->voices + i;
        uint8_t *q = p + 3;
        p = head(p, v->channel, 9);
        while (q != first + 3 && q[-5] > v->channel) {
            *q = q[-5];
            q -= 5;
        }
        *q = v->channel;
        v->level = 0;
    }
}

bool av_audio_external_idle_all(av_audio_external *x)
{
    av_audio *a = &x->state;
    if (!ready(a)) return false;
    uint8_t *p = reserve(a, 5u * a->owned);
    if (!p) return false;
    idle_block(a, p);
    return true;
}

bool av_audio_external_send(av_audio_external *x)
{
    av_audio *a = &x->state;
    if (!ready(a) || a->vdp->status != AV_VDP_OK) return false;
    if (!a->used) return true;
    if (!av_vdp_send(a->vdp, a->wire, a->used)) return false;
    a->used = 0;
    x->needs_barrier = true;
    return true;
}

bool av_audio_external_release(av_audio_external *x)
{
    av_audio *a = &x->state;
    if (!a->vdp) return true;
    if (a->vdp->status == AV_VDP_PENDING) return false;
    bool ok = a->vdp->status == AV_VDP_OK;
    a->used = 0;
    if (a->owned) {
        /* Only these writes bypass the normal transport on terminal failure.
         * Reuse the sorted IDLE block as the reverse reset list. */
        idle_block(a, a->wire);
        size_t n = 5u * a->owned;
        mos_puts((const char *)a->wire, n, 0);
        while (a->owned) {
            uint8_t k = a->wire[n - 2];
            uint8_t reset[] = {AV_AUDIO_RESET(k)};
            mos_puts((const char *)reset, sizeof reset, 0);
            n -= 5;
            --a->owned;
        }
    }
    a->vdp = NULL;
    if (ready(a)) a->status = AV_AUDIO_EMPTY;
    return ok;
}

#ifdef AGONVEC_AUDIO_DIAGNOSTICS
bool av_audio_external_barrier(av_audio_external *x)
{
    static const uint8_t cursor[] = {23, 0, 0x82};
    if (!ready(&x->state) || x->state.used ||
        !exchange(x, cursor, sizeof cursor, vdp_pflag_cursor, false)) return false;
    x->needs_barrier = false;
    return true;
}

bool av_audio_external_ack_gp(av_audio_external *x, const av_vdp *vdp,
                              uint8_t drain_result)
{
    if (!x || !ready(&x->state) || x->state.used || !vdp || x->state.vdp != vdp ||
        vdp->status != AV_VDP_OK ||
        (drain_result != AV_VDP_READY && drain_result != AV_VDP_BLOCKED)) return false;
    x->needs_barrier = false;
    return true;
}

static av_audio_voice *query_voice(av_audio_external *x, unsigned slot)
{
    return x->state.used || x->needs_barrier ? NULL : voice(&x->state, slot);
}

bool av_audio_external_query_status(av_audio_external *x, unsigned slot)
{
    av_audio_voice *v = query_voice(x, slot);
    if (!v) return false;
    uint8_t cmd[] = {AV_AUDIO_HEADER(v->channel, 1)};
    return exchange(x, cmd, sizeof cmd, vdp_pflag_audio, false);
}

bool av_audio_external_query_idle(av_audio_external *x, unsigned slot)
{
    av_audio_voice *v = query_voice(x, slot);
    if (!v) return false;
    uint8_t cmd[] = {AV_AUDIO_HEADER(v->channel, 9)};
    if (!exchange(x, cmd, sizeof cmd, vdp_pflag_audio, false)) return false;
    if (x->reply == 1) v->level = 0;
    x->state.status = AV_AUDIO_LIVE;
    return true;
}

bool av_audio_external_query_play(av_audio_external *x, unsigned slot, unsigned volume,
                                  unsigned frequency, unsigned ms)
{
    av_audio_voice *v = query_voice(x, slot);
    if (!v || !valid_note(volume, frequency, ms)) return false;
    uint8_t cmd[10];
    note(cmd, v->channel, volume, frequency, ms);
    if (!exchange(x, cmd, sizeof cmd, vdp_pflag_audio, false)) return false;
    if (x->reply == 1) started(v, volume, frequency, ms);
    x->state.status = AV_AUDIO_LIVE;
    return true;
}
#endif
