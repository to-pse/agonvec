/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_AUDIO_H
#define AGONVEC_AUDIO_H

#include <agonvec/vdp.h>

enum {
    AV_AUDIO_SQUARE, AV_AUDIO_TRIANGLE, AV_AUDIO_SAW, AV_AUDIO_SINE,
    AV_AUDIO_NOISE, AV_AUDIO_VIC_NOISE
};
enum {
    AV_AUDIO_EMPTY, AV_AUDIO_SETUP, AV_AUDIO_LIVE, AV_AUDIO_MUTED,
    AV_AUDIO_REJECTED, AV_AUDIO_TRANSPORT
};
enum { AV_AUDIO_CHANNELS = 32, AV_AUDIO_MIN_BYTES = 15, AV_AUDIO_FOREVER = 65535 };

/* Specify channel and wave. The remaining fields cache commands, not VDP
 * playback status. Use the zero-based plan index for all live operations. */
typedef struct {
    uint8_t channel, wave, level; /* level: zero if stopped, 128 for timed notes */
    uint16_t frequency;
} av_audio_voice;

typedef struct {
    av_vdp *vdp;
    av_audio_voice *voices;
    uint8_t *wire;
    size_t capacity, used;
    uint8_t owned, status;
} av_audio;

/* Zero-initialize audio. Reserve the distinct physical channels exclusively.
 * Both caller spans remain borrowed until release, even on partial failure. */
bool av_audio_init(av_audio *audio, av_vdp *vdp, av_audio_voice *voices, size_t count,
                   uint8_t *wire, size_t capacity);

/* Optional checked setup: one complete envelope, local rate or duty packet
 * addressed to a physical channel in the plan. Before live commands only. */
#define AV_AUDIO_HEADER(channel, op) 23, 0, 0x85, (channel), (op)
#define AV_AUDIO_LE(value) (uint8_t)(value), (uint8_t)((uint16_t)(value) >> 8)
#define AV_AUDIO_ADSR(channel, attack, decay, sustain, release) \
    AV_AUDIO_HEADER(channel, 6), 1, AV_AUDIO_LE(attack), AV_AUDIO_LE(decay), \
    (sustain), AV_AUDIO_LE(release)
bool av_audio_config(av_audio *audio, const uint8_t *packet, size_t length);

/* Queue in order. Flush at an event boundary and before unrelated output.
 * A full span flushes automatically, never splitting a stop/play pair. */
bool av_audio_play(av_audio *audio, unsigned slot, unsigned volume,
                   unsigned frequency, unsigned ms);
bool av_audio_frequency(av_audio *audio, unsigned slot, unsigned frequency);
/* Positive volume changes are for continuous notes. Zero always stops. */
bool av_audio_volume(av_audio *audio, unsigned slot, unsigned volume);
bool av_audio_wave(av_audio *audio, unsigned slot, unsigned wave);
bool av_audio_stop(av_audio *audio, unsigned slot);
bool av_audio_flush(av_audio *audio);

/* Stop and submit. Unmuting does not restart notes. Release discards unsent
 * events and silences only confirmed channels; call it also after failure. */
bool av_audio_stop_all(av_audio *audio);
bool av_audio_mute(av_audio *audio, bool muted);
bool av_audio_release(av_audio *audio);

#endif
