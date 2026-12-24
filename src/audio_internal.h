/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * AGONZONE vdp_audio.inc and sound.inc; AGONOIDS sound.c and UFO voice. */
#ifndef AGONVEC_AUDIO_INTERNAL_H
#define AGONVEC_AUDIO_INTERNAL_H

#include <agonvec/audio.h>

enum { TIMED = 128 };

/* Each owner supplies its checked request and overflow policy. Keep them
 * statically bound: no mode field or indirect calls on the ADL live path. */
static bool request(av_audio *a, const uint8_t *p, size_t n);
static bool make_room(av_audio *a);

static inline bool bind_plan(av_audio *a, av_vdp *vdp, av_audio_voice *voices,
                             size_t count, uint8_t *wire, size_t capacity)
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
    return true;
}

static inline bool setup(av_audio *a, av_audio_voice *voices, size_t count)
{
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

static inline bool configure(av_audio *a, const uint8_t *p, size_t n)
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

static uint8_t *reserve(av_audio *a, unsigned n)
{
    if (n > a->capacity - a->used && !make_room(a)) return NULL;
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

static inline bool valid_note(unsigned volume, unsigned frequency, unsigned ms)
{
    return volume && volume <= 127 && frequency <= UINT16_MAX && ms && ms <= UINT16_MAX;
}

static inline void note(uint8_t *p, uint8_t channel, unsigned volume,
                        unsigned frequency, unsigned ms)
{
    p = head(p, channel, 0);
    *p++ = volume;
    *p++ = frequency;
    *p++ = frequency >> 8;
    *p++ = ms;
    *p = ms >> 8;
}

static inline void started(av_audio_voice *v, unsigned volume, unsigned frequency, unsigned ms)
{
    v->level = ms == AV_AUDIO_FOREVER ? volume : TIMED;
    v->frequency = frequency;
}

static inline bool play(av_audio *a, av_audio_voice *v, unsigned volume,
                        unsigned frequency, unsigned ms, bool idle)
{
    uint8_t *p = reserve(a, idle ? 15 : 10);
    if (!p) return false;
    if (idle) p = head(p, v->channel, 9);
    note(p, v->channel, volume, frequency, ms);
    started(v, volume, frequency, ms);
    return true;
}

static inline bool tune(av_audio *a, unsigned slot, unsigned frequency)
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

static inline bool level(av_audio *a, unsigned slot, unsigned volume)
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

#define AV_AUDIO_RESET(k) AV_AUDIO_HEADER(k, 6), 0, AV_AUDIO_HEADER(k, 7), 0, \
                          AV_AUDIO_HEADER(k, 4), 0

#endif
