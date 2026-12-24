/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE vdp_audio.inc and sound.inc; AGONOIDS sound.c and UFO voice. */
#include "audio_internal.h"
#include "vdp_internal.h"

static bool request(av_audio *a, const uint8_t *p, size_t n)
{
    if (av_vdp_audio_request(a->vdp, p, n)) return true;
    a->status = a->vdp->status == AV_VDP_OK ? AV_AUDIO_REJECTED : AV_AUDIO_TRANSPORT;
    return false;
}

bool av_audio_init(av_audio *a, av_vdp *vdp, av_audio_voice *voices, size_t count,
                   uint8_t *wire, size_t capacity)
{
    if (!bind_plan(a, vdp, voices, count, wire, capacity)) return false;
    /* MOS retains only the last audio reply. Fence any previous traffic
     * once, reusing an outstanding graphics GP if there is one. */
    if ((vdp->status == AV_VDP_OK && !av_vdp_request(vdp)) || !av_vdp_drain(vdp)) {
        a->status = AV_AUDIO_TRANSPORT;
        return false;
    }
    return setup(a, voices, count);
}

bool av_audio_config(av_audio *a, const uint8_t *p, size_t n)
{
    return configure(a, p, n);
}

bool av_audio_flush(av_audio *a)
{
    if (!ready(a)) return false;
    if (!a->used) return true;
    if (!av_vdp_send(a->vdp, a->wire, a->used)) {
        a->status = AV_AUDIO_TRANSPORT;
        return false;
    }
    a->used = 0;
    return true;
}

static bool make_room(av_audio *a)
{
    return av_audio_flush(a);
}

bool av_audio_play(av_audio *a, unsigned slot, unsigned volume, unsigned frequency, unsigned ms)
{
    av_audio_voice *v = voice(a, slot);
    if (!v || !valid_note(volume, frequency, ms)) return false;
    if (a->status == AV_AUDIO_MUTED) return true;
    /* PLAY can be refused while busy. Never infer expiry from frame time. */
    return play(a, v, volume, frequency, ms, v->level != 0);
}

bool av_audio_frequency(av_audio *a, unsigned slot, unsigned frequency)
{
    return tune(a, slot, frequency);
}

bool av_audio_volume(av_audio *a, unsigned slot, unsigned volume)
{
    return level(a, slot, volume);
}

bool av_audio_stop(av_audio *a, unsigned slot)
{
    return av_audio_volume(a, slot, 0);
}

bool av_audio_wave(av_audio *a, unsigned slot, unsigned wave)
{
    av_audio_voice *v = voice(a, slot);
    if (!v || wave > AV_AUDIO_VIC_NOISE) return false;
    if (v->wave == wave) return true;
    uint8_t *p = reserve(a, v->level ? 11 : 6);
    if (!p) return false;
    if (v->level) p = head(p, v->channel, 9);
    *head(p, v->channel, 4) = wave;
    v->wave = wave;
    v->level = 0;
    return true;
}

bool av_audio_stop_all(av_audio *a)
{
    for (unsigned i = 0; i < a->owned; ++i)
        if (!av_audio_stop(a, i)) return false;
    return av_audio_flush(a);
}

bool av_audio_mute(av_audio *a, bool muted)
{
    if (!ready(a)) return false;
    if (muted) {
        if (!av_audio_stop_all(a)) return false;
        a->status = AV_AUDIO_MUTED;
    } else if (a->status == AV_AUDIO_MUTED) a->status = AV_AUDIO_LIVE;
    return true;
}

bool av_audio_release(av_audio *a)
{
    if (a->status == AV_AUDIO_EMPTY) return true;
    a->used = 0;
    av_vdp *vdp = a->vdp;
    bool ok = av_vdp_drain(vdp);
    if (!a->owned) {
        a->status = AV_AUDIO_EMPTY;
        return ok;
    }
    while (a->owned) {
        av_audio_voice *v = &a->voices[--a->owned];
        uint8_t k = v->channel;
        uint8_t reset[] = {AV_AUDIO_HEADER(k, 9), AV_AUDIO_RESET(k)};
        if (ok) ok = av_vdp_send(vdp, reset, sizeof reset);
        if (!ok) av_vdp_audio_idle(k);
        v->level = 0;
    }
    a->status = AV_AUDIO_EMPTY;
    return ok && av_vdp_request(vdp) && av_vdp_drain(vdp);
}
