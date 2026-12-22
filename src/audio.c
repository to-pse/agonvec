/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE vdp_audio.inc and sound.inc; AGONOIDS sound.c and UFO voice. */
#include <agonvec/audio.h>
#include "vdp_internal.h"

enum { TIMED = 128 };

static bool request(av_audio *a, const uint8_t *p, size_t n)
{
    if (av_vdp_audio_request(a->vdp, p, n)) return true;
    a->status = a->vdp->status == AV_VDP_OK ? AV_AUDIO_REJECTED : AV_AUDIO_TRANSPORT;
    return false;
}

bool av_audio_init(av_audio *a, av_vdp *vdp, av_audio_voice *voices, size_t count,
                   uint8_t *wire, size_t capacity)
{
    if (!a || a->status != AV_AUDIO_EMPTY || !vdp || !voices || !count ||
        count > AV_AUDIO_CHANNELS || !wire || capacity < AV_AUDIO_MIN_BYTES ||
        capacity > UINT16_MAX) return false;
    for (unsigned i = 0; i < count; ++i) {
        if (voices[i].channel >= AV_AUDIO_CHANNELS || voices[i].wave > AV_AUDIO_VIC_NOISE)
            return false;
        for (unsigned j = 0; j < i; ++j)
            if (voices[j].channel == voices[i].channel) return false;
    }
    a->vdp = vdp;
    a->voices = voices;
    a->wire = wire;
    a->capacity = capacity;
    a->used = 0;
    a->status = AV_AUDIO_SETUP;
    /* MOS retains only the last audio reply. Fence any previous traffic
     * once, reusing an outstanding graphics GP if there is one. */
    if ((vdp->status == AV_VDP_OK && !av_vdp_request(vdp)) || !av_vdp_drain(vdp)) {
        a->status = AV_AUDIO_TRANSPORT;
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        av_audio_voice *v = &voices[i];
        uint8_t cmd[] = {AV_AUDIO_HEADER(v->channel, 8), 0};
        if (!request(a, cmd, 5)) return false;
        ++a->owned;
        v->level = 0;
        /* Idle, detach both envelopes, then attach a fresh generator.
         * The VDP only parses envelope bodies after a successful enable. */
        cmd[4] = 9;
        if (!request(a, cmd, 5)) return false;
        cmd[4] = 6;
        if (!request(a, cmd, 6)) return false;
        cmd[4] = 7;
        if (!request(a, cmd, 6)) return false;
        cmd[4] = 4;
        cmd[5] = v->wave;
        if (!request(a, cmd, 6)) return false;
    }
    return true;
}

/* Validate the whole command before writing any variable-length bytes. */
static bool valid(const uint8_t *p, size_t n, uint8_t wave)
{
    switch (p[4]) {
    case 6:
        if (p[5] == 1) return n == 13 && p[10] <= 127;
        /* AGONZONE's multiphase attack, empty sustain and release. */
        if (p[5] != 2 || n < 12 || n != 9u + 3u * p[6] || p[n - 2] || p[n - 1])
            return false;
        for (unsigned j = 7; j < n - 2; j += 3)
            if (p[j] > 127) return false;
        return true;
    case 7:
        /* 1..255 ms steps keep the total duration within the VDP's uint32_t. */
        if (n < 10 || p[5] != 1 || !p[6] || p[7] > 1 || !p[8] || p[9] ||
            n != 10u + 4u * p[6]) return false;
        for (unsigned j = 12; j < n; j += 4)
            if (!(p[j] | p[j + 1])) return false;
        return true;
    case 13: return n == 7 && (p[5] | p[6]); /* local generator rate */
    case 14: return n == 7 && wave == AV_AUDIO_SQUARE && !p[5]; /* duty */
    default: return false;
    }
}

bool av_audio_config(av_audio *a, const uint8_t *p, size_t n)
{
    if (a->status != AV_AUDIO_SETUP || !p || n < 6 ||
        p[0] != 23 || p[1] || p[2] != 0x85) return false;
    for (unsigned i = 0; i < a->owned; ++i)
        if (a->voices[i].channel == p[3])
            return valid(p, n, a->voices[i].wave) && request(a, p, n);
    return false;
}

static inline bool ready(const av_audio *a)
{
    return a->status >= AV_AUDIO_SETUP && a->status <= AV_AUDIO_MUTED;
}

/* Keep one checked slot calculation: otherwise ADL repeats a 24-bit
 * multiply for individual members of the same five-byte voice. */
static __attribute__((noinline)) av_audio_voice *voice(av_audio *a, unsigned slot)
{
    return ready(a) && slot < a->owned ? a->voices + slot : NULL;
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

static uint8_t *reserve(av_audio *a, unsigned n)
{
    if (n > a->capacity - a->used && !av_audio_flush(a)) return NULL;
    uint8_t *p = a->wire + a->used;
    a->used += n;
    if (a->status == AV_AUDIO_SETUP) a->status = AV_AUDIO_LIVE;
    return p;
}

static inline uint8_t *head(uint8_t *p, uint8_t channel, uint8_t op)
{
    *p++ = 23;
    *p++ = 0;
    *p++ = 0x85;
    *p++ = channel;
    *p++ = op;
    return p;
}

bool av_audio_play(av_audio *a, unsigned slot, unsigned volume, unsigned frequency, unsigned ms)
{
    av_audio_voice *v = voice(a, slot);
    if (!v || !volume || volume > 127 ||
        frequency > UINT16_MAX || !ms || ms > UINT16_MAX) return false;
    if (a->status == AV_AUDIO_MUTED) return true;
    /* PLAY can be refused while busy. Never infer expiry from frame time. */
    uint8_t *p = reserve(a, v->level ? 15 : 10);
    if (!p) return false;
    if (v->level) p = head(p, v->channel, 9);
    p = head(p, v->channel, 0);
    *p++ = volume;
    *p++ = frequency;
    *p++ = frequency >> 8;
    *p++ = ms;
    *p = ms >> 8;
    v->level = ms == AV_AUDIO_FOREVER ? volume : TIMED;
    v->frequency = frequency;
    return true;
}

bool av_audio_frequency(av_audio *a, unsigned slot, unsigned frequency)
{
    av_audio_voice *v = voice(a, slot);
    if (!v || frequency > UINT16_MAX) return false;
    if (!v->level || v->frequency == frequency) return true;
    uint8_t *p = reserve(a, 7);
    if (!p) return false;
    p = head(p, v->channel, 3);
    *p++ = frequency;
    *p = frequency >> 8;
    v->frequency = frequency;
    return true;
}

bool av_audio_volume(av_audio *a, unsigned slot, unsigned volume)
{
    av_audio_voice *v = voice(a, slot);
    if (!v || volume > 127) return false;
    /* A positive VOLUME on an expired note would start an endless tone. */
    if (volume && v->level == TIMED) return false;
    if (!v->level || v->level == volume) return true;
    uint8_t *p = reserve(a, volume ? 6 : 5);
    if (!p) return false;
    if (volume) *head(p, v->channel, 2) = volume;
    else head(p, v->channel, 9);
    v->level = volume;
    return true;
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
        uint8_t reset[] = {AV_AUDIO_HEADER(k, 9), AV_AUDIO_HEADER(k, 6), 0,
                           AV_AUDIO_HEADER(k, 7), 0, AV_AUDIO_HEADER(k, 4), 0};
        if (ok) ok = av_vdp_send(vdp, reset, sizeof reset);
        if (!ok) av_vdp_audio_idle(k);
        v->level = 0;
    }
    a->status = AV_AUDIO_EMPTY;
    return ok && av_vdp_request(vdp) && av_vdp_drain(vdp);
}
