/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_AUDIO_CASES_H
#define AGONVEC_TEST_AUDIO_CASES_H

#include <agonvec/audio.h>
#include <agon/mos.h>
#include <string.h>

static uint8_t bytes[320];
static unsigned size, writes, polls, reject, silent, wrong;
static bool bad;

static void reset(void)
{
    size = writes = polls = reject = silent = wrong = 0;
    bad = false;
}

/* Fake VDP has no audio device. Feed setup replies into the real MOS
 * fields and let the transport itself clear/check flags and wait. */
static bool capture(const char *data, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)data;
    if (delimiter || !n) bad = true;
    if (n == 4 && p[0] == 23 && !p[1] && p[2] == 0x80) {
        ++polls;
        return true;
    }
    if (size + n > sizeof bytes) {
        bad = true;
        return false;
    }
    memcpy(bytes + size, p, n);
    size += n;
    ++writes;
    if (n >= 5 && *p == 23 && p[2] == 0x85 && writes != silent) {
        sys_vars->audioChannel = p[3] + (writes == wrong);
        sys_vars->audioSuccess = writes != reject;
        sys_vars->vdp_pflags |= vdp_pflag_audio;
    }
    return false;
}

static const char *audio_cases(void)
{
#define CHECK(test, msg) do { if (!(test)) return msg; } while (0)
    static const uint8_t setup[] = {
        23,0,133,4,8, 23,0,133,4,9, 23,0,133,4,6,0, 23,0,133,4,7,0, 23,0,133,4,4,0,
        23,0,133,13,8, 23,0,133,13,9, 23,0,133,13,6,0, 23,0,133,13,7,0, 23,0,133,13,4,5
    };
    static const uint8_t release[] = {
        23,0,133,13,9, 23,0,133,13,6,0, 23,0,133,13,7,0, 23,0,133,13,4,0,
        23,0,133,4,9, 23,0,133,4,6,0, 23,0,133,4,7,0, 23,0,133,4,4,0
    };
    static const uint8_t adsr[] = {AV_AUDIO_ADSR(13, 3, 144, 30, 300)};
    static const uint8_t expected[] = {23,0,133,13,6,1,3,0,144,0,30,44,1};
    static const uint8_t phases[] = {23,0,133,4,6,2,2,127,0,0,0,130,0,0,0};
    static const uint8_t sweep[] = {23,0,133,4,7,1,2,1,4,0,10,0,6,0,249,255,12,0};
    static const uint8_t rate[] = {23,0,133,13,13,0,240};
    static const uint8_t duty[] = {23,0,133,4,14,0,48};
    static const uint8_t foreign[] = {23,0,133,255,13,0,240};
    static const uint8_t sample[] = {23,0,133,4,4,8,1,0};
    static const uint8_t plot[] = {25,4,1,0,2,0};
    static const uint8_t events[] = {
        23,0,133,4,0,32,184,1,255,255, 23,0,133,13,0,55,76,0,8,4,
        23,0,133,4,3,112,3, 23,0,133,4,2,21,
        23,0,133,13,9, 23,0,133,13,0,40,52,18,1,0
    };
    av_vdp v;
    av_audio a = {0};
    av_audio_voice voices[] = {{.channel=4}, {.channel=4, .wave=AV_AUDIO_VIC_NOISE}};
    uint8_t wire[49];
    wire[48] = 0x55;
    av_vdp_init(&v);
    reset();
    CHECK(!av_audio_init(&a, &v, voices, 2, wire, 48), "duplicate");
    voices[1].channel = 32;
    CHECK(!av_audio_init(&a, &v, voices, 2, wire, 48), "channel");
    voices[1].channel = 13;
    CHECK(!av_audio_init(&a, &v, voices, 0, wire, 48) &&
          !av_audio_init(&a, &v, voices, 2, wire, 14) &&
          !av_audio_play(&a, 0, 1, 1, 1) && !writes && !polls, "plan");
    CHECK(av_vdp_request(&v) && av_audio_init(&a, &v, voices, 2, wire, 48) &&
          a.owned == 2 && size == sizeof setup && !memcmp(bytes, setup, size) &&
          polls == 1 && writes == 10 && !bad &&
          !av_audio_init(&a, &v, voices, 2, wire, 48), "setup");
    reset();
#define CONFIG(packet) av_audio_config(&a, packet, sizeof packet)
    CHECK(!CONFIG(foreign) && !CONFIG(sample) && !av_audio_config(&a, sweep, sizeof sweep - 1) &&
          !av_audio_config(&a, phases, sizeof phases - 2) && !writes, "config bounds");
    CHECK(CONFIG(adsr) && !memcmp(bytes, expected, sizeof expected) &&
          CONFIG(phases) && CONFIG(sweep) && CONFIG(rate) && CONFIG(duty) &&
          writes == 5 && !polls && !bad, "config");
    reset();
    CHECK(!av_audio_play(&a, 2, 1, 1, 1) && !av_audio_play(&a, 1, 128, 1, 1) &&
          !av_audio_play(&a, 1, 1, 65536, 1) && !av_audio_play(&a, 1, 1, 1, 0) &&
          !av_audio_play(&a, 1, 1, 1, 65536) && !av_audio_wave(&a, 1, 8) &&
          !av_audio_volume(&a, 0, 128) && !av_audio_frequency(&a, 0, 65536) &&
          !a.used, "parameters");
    CHECK(av_vdp_send(&v, plot, sizeof plot) && av_vdp_request(&v) &&
          av_audio_play(&a, 0, 32, 440, AV_AUDIO_FOREVER) && !CONFIG(duty) &&
          av_audio_play(&a, 1, 55, 76, 1032) && !av_audio_volume(&a, 1, 40) &&
          av_audio_frequency(&a, 0, 440) && av_audio_volume(&a, 0, 32) &&
          av_audio_frequency(&a, 0, 880) && av_audio_volume(&a, 0, 21) &&
          av_audio_play(&a, 1, 40, 0x1234, 1) &&
          a.used == 48 && v.status == AV_VDP_PENDING && writes == 1 &&
          av_audio_flush(&a) && v.status == AV_VDP_OK && polls == 1 && writes == 2 &&
          size == sizeof plot + sizeof events && !memcmp(bytes, plot, sizeof plot) &&
          !memcmp(bytes + sizeof plot, events, sizeof events) && wire[48] == 0x55, "burst");
    CHECK(av_audio_frequency(&a, 0, 880) && av_audio_volume(&a, 0, 21) &&
          av_audio_wave(&a, 1, AV_AUDIO_VIC_NOISE) && av_audio_flush(&a) &&
          writes == 2, "unchanged");
    reset();
    static const uint8_t stop[] = {23,0,133,4,9, 23,0,133,13,9};
    CHECK(av_audio_stop(&a, 0) && av_audio_stop(&a, 0) && av_audio_mute(&a, true) &&
          av_audio_play(&a, 1, 10, 0, 1) && av_audio_frequency(&a, 0, 100) &&
          av_audio_volume(&a, 1, 30) && av_audio_mute(&a, true) && av_audio_flush(&a) &&
          size == sizeof stop && !memcmp(bytes, stop, size) && writes == 1, "mute");
    reset();
    static const uint8_t change[] = {
        23,0,133,4,0,10,0,1,255,255, 23,0,133,4,9, 23,0,133,4,4,4,
        23,0,133,4,0,20,0,0,100,0, 23,0,133,4,9
    };
    CHECK(av_audio_mute(&a, false) && !a.used && av_audio_play(&a, 0, 10, 256, 65535) &&
          av_audio_wave(&a, 0, AV_AUDIO_NOISE) && av_audio_play(&a, 0, 20, 0, 100) &&
          av_audio_volume(&a, 0, 0) && av_audio_stop_all(&a) &&
          size == sizeof change && !memcmp(bytes, change, size), "wave");
    reset();
    CHECK(av_audio_play(&a, 1, 40, 88, 10) && av_audio_release(&a) &&
          !a.owned && !a.used && size == sizeof release && !memcmp(bytes, release, size) &&
          av_audio_release(&a) && writes == 2 && polls == 1 && !bad, "release");
    reset();
    reject = 6;
    CHECK(!av_audio_init(&a, &v, voices, 2, wire, 15) && a.status == AV_AUDIO_REJECTED &&
          a.owned == 1 && !av_audio_play(&a, 0, 1, 1, 1) && av_audio_release(&a) &&
          size == 33 + 23 && !memcmp(bytes + 33, release + 23, 23), "enable failure");
    reset();
    reject = 8;
    CHECK(!av_audio_init(&a, &v, voices, 2, wire, 15) && a.owned == 2 &&
          av_audio_release(&a) && !memcmp(bytes + size - sizeof release, release, sizeof release),
          "partial");
    reset();
    CHECK(av_audio_init(&a, &v, voices, 2, wire, 15), "small setup");
    reset();
    CHECK(av_audio_play(&a, 1, 55, 76, 1032) && av_audio_play(&a, 1, 40, 0x1234, 1) &&
          size == 10 && !memcmp(bytes, events + 10, 10) && a.used == 15 &&
          av_audio_flush(&a) && !memcmp(bytes + 10, events + 33, 15) &&
          writes == 2 && !polls && av_audio_release(&a), "early flush");
    reset();
    uint8_t burst[144];
    CHECK(av_audio_init(&a, &v, voices, 2, burst, sizeof burst), "burst setup");
    reset();
    CHECK(av_vdp_send(&v, plot, sizeof plot), "geometry");
    for (unsigned i = 0; i < 9; ++i)
        CHECK(av_audio_play(&a, 0, 10, i, 50), "catch-up");
    CHECK(av_audio_stop(&a, 0) && a.used == 135 && av_audio_flush(&a) &&
          size == sizeof plot + 135 && writes == 2 && !polls && !bad, "peak");
    for (unsigned i = 0; i < 9; ++i)
        CHECK(bytes[sizeof plot + i * 15 + 6] == i, "event order");
    CHECK(av_audio_play(&a, 1, 12, 300, AV_AUDIO_FOREVER) && av_audio_flush(&a) &&
          av_vdp_request(&v) && av_vdp_drain(&v), "running");
    reset();
    CHECK(av_audio_frequency(&a, 1, 400), "queued tune");
    ++v.last; /* Simulate a desynchronised graphics owner. */
    CHECK(!av_vdp_request(&v) &&
          !av_audio_flush(&a) && !av_audio_flush(&a) && !writes &&
          !av_audio_release(&a) && size == 10 && !memcmp(bytes, stop + 5, 5) &&
          !memcmp(bytes + 5, stop, 5), "emergency stop");
    av_vdp_init(&v);
    reset();
    wrong = 2;
    CHECK(!av_audio_init(&a, &v, voices, 2, wire, 15) && a.owned == 1 &&
          a.status == AV_AUDIO_TRANSPORT && v.status == AV_VDP_MISMATCH &&
          !av_audio_release(&a) && size == 15 && !memcmp(bytes + 10, stop, 5), "wrong channel");
    /* Isolated new stream: no late replies from this fixture. */
    av_vdp_init(&v);
    reset();
    silent = 1;
    CHECK(!av_audio_init(&a, &v, voices, 2, wire, 15) && !a.owned &&
          v.status == AV_VDP_TIMEOUT && !av_audio_release(&a) && writes == 1, "timeout");
    return NULL;
#undef CONFIG
#undef CHECK
}
#endif
