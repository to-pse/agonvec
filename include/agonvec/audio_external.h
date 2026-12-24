/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_AUDIO_EXTERNAL_H
#define AGONVEC_AUDIO_EXTERNAL_H

#include <agonvec/audio.h>

/* Local terminal errors in state.status. Never written to the transport. */
enum { AV_AUDIO_TIMEOUT = AV_AUDIO_TRANSPORT + 1, AV_AUDIO_MISMATCH };

/* Zero-initialize. Inspect state (owned, used, status) but never pass it
 * to automatic audio calls. reply is valid only after a matched response. */
typedef struct {
    av_audio state;
    size_t setup_bytes;
    uint8_t reply;
    bool needs_barrier;
} av_audio_external;

/* Start on a quiescent stream. Capacity >= max(15, 5*count). No implicit
 * drain or GP. Release even after partial setup. */
bool av_audio_external_init(av_audio_external *audio, av_vdp *vdp,
                            av_audio_voice *voices, size_t count,
                            uint8_t *wire, size_t capacity);
bool av_audio_external_config(av_audio_external *audio, const uint8_t *packet, size_t length);

/* Append only. PLAY is bare; retrigger always appends IDLE and PLAY together.
 * IDLE bypasses the cache. Only send submits the queued block. */
bool av_audio_external_play(av_audio_external *audio, unsigned slot, unsigned volume,
                            unsigned frequency, unsigned ms);
bool av_audio_external_retrigger(av_audio_external *audio, unsigned slot, unsigned volume,
                                 unsigned frequency, unsigned ms);
bool av_audio_external_frequency(av_audio_external *audio, unsigned slot, unsigned frequency);
bool av_audio_external_volume(av_audio_external *audio, unsigned slot, unsigned volume);
bool av_audio_external_idle(av_audio_external *audio, unsigned slot);
bool av_audio_external_idle_all(av_audio_external *audio);
bool av_audio_external_send(av_audio_external *audio);

/* Reject pending. Otherwise discard queued events, idle ascending, reset
 * descending, even on a terminal transport fault (then return false). */
bool av_audio_external_release(av_audio_external *audio);

#ifdef AGONVEC_AUDIO_DIAGNOSTICS
/* Empty queue only. Barrier after unchecked traffic. A true query result
 * means a matched reply, including reply == 0 for a refused bare PLAY. */
bool av_audio_external_barrier(av_audio_external *audio);
/* In place of a cursor barrier, pass the measured frame GP's drain result.
 * Caller guarantees ordered replies, request after the last audio write
 * and no later audio write. See docs/audio.md for the frame contract. */
bool av_audio_external_ack_gp(av_audio_external *audio, const av_vdp *vdp,
                              uint8_t drain_result);
bool av_audio_external_query_status(av_audio_external *audio, unsigned slot);
bool av_audio_external_query_idle(av_audio_external *audio, unsigned slot);
bool av_audio_external_query_play(av_audio_external *audio, unsigned slot, unsigned volume,
                                  unsigned frequency, unsigned ms);
#endif

#endif
