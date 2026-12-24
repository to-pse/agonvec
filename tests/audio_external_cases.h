/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_AUDIO_EXTERNAL_CASES_H
#define AGONVEC_TEST_AUDIO_EXTERNAL_CASES_H

#include <agonvec/audio_external.h>
#include <agon/mos.h>
#include <string.h>

static volatile SYSVAR vars;
static uint8_t gp, wire[145], data[1100], lengths[110];
static av_vdp transport;
static av_audio_external owner;
static av_audio_voice voices[14];
static unsigned size, writes, probes, fail_at, delay, step;
static uint8_t result;
static bool wrong, bad, checked;
static uint32_t tick;
#ifndef __ez80__
static unsigned reads;
#endif

static void reset_trace(bool replies)
{
    writes = size = probes = fail_at = delay = step = 0;
    wrong = bad = false;
    checked = replies;
    result = 1;
    tick = UINT32_MAX - 25;
    vars.vdp_pflags = 0x80 | vdp_pflag_audio | vdp_pflag_cursor;
}

static void record(const char *s, size_t n, char delimiter)
{
    const uint8_t *p = (const uint8_t *)s;
    if (delimiter || n < 3 || writes >= sizeof lengths || n > sizeof data - size) {
        bad = true;
        return;
    }
    memcpy(data + size, p, n);
    lengths[writes++] = n;
    size += n;
    if (*p != 23 || p[1] || !(vars.vdp_pflags & 0x80)) bad = true;
    if (p[2] == 0x80 && n == 4) {
        gp = p[3];
        return;
    }
    bool cursor = p[2] == 0x82;
    if (cursor ? n != 3 : (p[2] != 0x85 || n < 5)) bad = true;
    uint8_t flag = cursor ? vdp_pflag_cursor : vdp_pflag_audio;
    if (!checked) {
        if (!(vars.vdp_pflags & vdp_pflag_audio)) bad = true;
        return;
    }
    if ((vars.vdp_pflags & flag) || probes != writes - 1) bad = true;
    if (!cursor) {
        vars.audioChannel = p[3] + wrong;
        vars.audioSuccess = writes == fail_at ? 0 : result;
    }
    if (!delay) vars.vdp_pflags |= flag;
}

/* The first time sample must follow the write. Deliver a delayed reply
 * only at a group boundary, even when the clock stands still. */
static uint32_t sample(void)
{
    if (!writes || !checked) bad = true;
#ifndef __ez80__
    if (probes && delay && reads != 256) bad = true;
    reads = 0;
#endif
    if (probes && delay) {
        tick += step;
        if (probes == delay) vars.vdp_pflags |= vdp_pflag_audio;
    }
    ++probes;
    return tick;
}

static void fresh(void)
{
    gp = 17;
    transport = (av_vdp){.gp = &gp, .last = gp};
    owner = (av_audio_external){0};
    static const uint8_t waves[] = {1,1,4,5,0,0,0,0,0,0,2,0,0,4};
    for (unsigned i = 0; i < 14; ++i)
        voices[i] = (av_audio_voice){.channel = i, .wave = waves[i]};
    wire[144] = 0xa5;
    reset_trace(true);
}

static bool init(unsigned count, unsigned capacity)
{
    return av_audio_external_init(&owner, &transport, voices, count, wire, capacity);
}

/* Isolated Z14a packets 71..84: length followed by the exact wire span. */
static const uint8_t config[] = {
    13,23,0,133,2,6,1,2,0,48,0,26,194,1,
    7,23,0,133,3,13,0,240,
    13,23,0,133,3,6,1,3,0,96,0,56,194,1,
    13,23,0,133,4,6,1,2,0,144,0,23,54,1,
    50,23,0,133,4,7,1,10,0,4,0,10,0,6,0,249,255,12,0,6,0,12,0,250,255,12,0,
       5,0,12,0,252,255,12,0,3,0,12,0,254,255,12,0,1,0,12,0,255,255,12,0,
    7,23,0,133,5,14,0,48,
    22,23,0,133,7,7,1,3,1,8,0,7,0,8,0,9,0,8,0,13,0,8,0,
    51,23,0,133,8,6,2,14,127,0,0,127,130,0,0,0,0,0,130,0,127,0,0,127,130,0,
       0,0,0,0,130,0,127,0,0,127,130,0,0,0,0,0,130,0,127,0,0,127,130,0,0,0,
    42,23,0,133,9,7,1,8,1,4,0,15,0,4,0,19,0,4,0,27,0,4,0,40,0,4,0,
       216,255,4,0,229,255,4,0,237,255,4,0,241,255,4,0,
    42,23,0,133,10,7,1,8,0,4,0,151,255,8,0,191,255,8,0,220,255,10,0,239,255,12,0,
       248,255,14,0,252,255,16,0,254,255,24,0,255,255,24,0,
    13,23,0,133,10,6,1,3,0,105,0,68,24,1,
    7,23,0,133,11,13,183,63,
    7,23,0,133,12,13,19,64,
    13,23,0,133,13,6,1,3,0,144,0,30,44,1
};

static bool released(const uint8_t *channels, unsigned count, bool ok)
{
    reset_trace(false);
    uint8_t status = transport.status;
    if (av_audio_external_release(&owner) != ok || transport.status != status ||
        owner.state.used || owner.state.owned || !av_audio_external_release(&owner) ||
        writes != (count ? count + 1 : 0) || size != 23 * count || bad || probes)
        return false;
    if (count && lengths[0] != 5 * count) return false;
    for (unsigned i = 0; i < count; ++i) {
        unsigned k = channels ? channels[i] : i;
        uint8_t idle[] = {23,0,133,k,9};
        uint8_t reset[] = {23,0,133,k,6,0,23,0,133,k,7,0,23,0,133,k,4,0};
        if (lengths[count-i] != 18 || memcmp(data + 5*i, idle, 5) ||
            memcmp(data + 5*count + 18*(count-1-i), reset, 18)) return false;
    }
    return true;
}

#define CHECK(test, msg) do { if (!(test)) return msg; } while (0)
static const char *profile(unsigned count, bool fatal)
{
    fresh();
    CHECK(!init(14, 69) && !init(2, 14) && !writes, "capacity");
    CHECK(init(count, 144) && owner.state.owned == count, "setup");
    static const uint8_t lens[] = {5,5,6,6,6};
    for (unsigned k = 0; k < count; ++k) {
        uint8_t expected[] = {23,0,133,k,8,23,0,133,k,9,23,0,133,k,6,0,
                              23,0,133,k,7,0,23,0,133,k,4,voices[k].wave};
        CHECK(!memcmp(data + 28*k, expected, 28) && !memcmp(lengths + 5*k, lens, 5),
              "channel");
    }
    CHECK(!av_audio_external_config(&owner, config+1, 12) && size == 28*count, "invalid");
    if (count == 14) {
        for (unsigned i = 0; i < sizeof config;) {
            unsigned n = config[i++], before = size;
            CHECK(n <= sizeof config - i && av_audio_external_config(&owner, config+i, n) &&
                  lengths[writes-1] == n && !memcmp(data + before, config+i, n), "packet");
            i += n;
        }
    }
    CHECK(size == (count == 14 ? 692 : 56) && owner.setup_bytes == size && owner.reply == 1 &&
          writes == (count == 14 ? 84 : 10) && probes == writes && !bad, "setup trace");
    reset_trace(false);
    CHECK(av_audio_external_idle_all(&owner) && !writes && owner.state.used == 5*count &&
          av_audio_external_send(&owner) && writes == 1 && size == 5*count && !probes && !bad,
          "all inactive");
#ifdef AGONVEC_AUDIO_DIAGNOSTICS
    reset_trace(true);
    CHECK(!av_audio_external_query_status(&owner, 0) && !writes &&
          av_audio_external_barrier(&owner) && lengths[0] == 3 && data[2] == 0x82, "barrier");
    result = 0xf8;
    for (unsigned k = 0; k < count; ++k) {
        uint8_t query[] = {23,0,133,k,1};
        CHECK(av_audio_external_query_status(&owner, k) && owner.reply == 0xf8 &&
              lengths[k+1] == 5 && !memcmp(data+3+5*k, query, 5), "status");
    }
    CHECK(writes == count+1 && probes == writes && !bad, "stopped");
    if (count == 14) {
        reset_trace(true);
        fail_at = 4;
        static const uint8_t busy[] = {23,0,133,2,9,23,0,133,2,0,28,0,0,50,0};
        static const uint8_t blocks[] = {3,5,10,10,5,10};
        CHECK(av_audio_external_barrier(&owner) && av_audio_external_query_idle(&owner,2) &&
              owner.reply == 1 && av_audio_external_query_play(&owner,2,28,0,50) &&
              owner.reply == 1 && av_audio_external_query_play(&owner,2,28,0,50) &&
              !owner.reply && av_audio_external_query_idle(&owner,2) && owner.reply == 1 &&
              av_audio_external_query_play(&owner,2,28,0,50) && owner.reply == 1 &&
              !memcmp(lengths,blocks,6) && !memcmp(data+3,busy,15) &&
              !memcmp(data+18,busy+5,10) && !memcmp(data+28,busy,15) &&
              writes == 6 && probes == 6 && !bad && transport.status == AV_VDP_OK, "busy");
    }
#endif
    CHECK(av_audio_external_play(&owner, 0, 12, 26, 65535), "queued");
    if (fatal) transport.status = AV_VDP_TIMEOUT;
    CHECK(released(NULL, count, !fatal), "release");
    CHECK(!fatal || (!init(2, 144) && transport.status == AV_VDP_TIMEOUT), "restart");
    return NULL;
}

static const char *faults(void)
{
    static const uint8_t channels[] = {4,29};
    fresh();
    voices[0].channel = voices[1].channel = 29;
    CHECK(!init(2, 15) && !writes, "duplicate");
    voices[1].channel = 4;
    fail_at = 6;
    CHECK(!init(2, 15) && owner.state.owned == 1 && owner.setup_bytes == 33 &&
          !owner.reply && owner.state.status == AV_AUDIO_REJECTED && probes == 6 && !bad &&
          released(channels+1, 1, true), "enable failure");
    fresh();
    voices[0].channel = 29;
    voices[1].channel = 4;
    fail_at = 8;
    CHECK(!init(2, 15) && owner.state.owned == 2 && owner.setup_bytes == 44 &&
          probes == 8 && !bad && released(channels, 2, true), "partial");
    fresh();
    fail_at = 16;
    CHECK(init(3, 15) && !av_audio_external_config(&owner, config+1, 13) &&
          owner.setup_bytes == 97 && probes == 16 && !bad, "config rejection");
    transport.status = AV_VDP_MISMATCH;
    CHECK(released(NULL, 3, false) && !init(2, 15) && transport.status == AV_VDP_MISMATCH,
          "fatal partial");
    fresh();
    CHECK(init(1, 15), "timed channel");
    static const uint8_t rate[] = {23,0,133,0,13,1,1};
    reset_trace(true);
    delay = 1;
    step = 59;
    CHECK(av_audio_external_config(&owner,rate,7) && probes == 2 && !bad, "wrap 59");
    reset_trace(true);
    delay = 2;
    step = 30;
    CHECK(!av_audio_external_config(&owner,rate,7) && probes == 3 && !bad &&
          owner.state.status == AV_AUDIO_TIMEOUT && owner.setup_bytes == 42 &&
          transport.status == AV_VDP_OK, "wrap 60");
    /* A matching reply has just arrived too late. Do not consume it. */
    CHECK(!av_audio_external_config(&owner,rate,7) && writes == 1 &&
          !av_audio_external_send(&owner) && released(NULL,1,true) && !init(1,15), "late");
    av_vdp_fence f = {.start=20};
    uint32_t gate = 25;
    CHECK(av_vdp_request_measured(&transport,&f) &&
          av_vdp_drain_measured(&transport,&f,&gate) == AV_VDP_READY &&
          f.end == gate && transport.last == 18 && !probes, "local recovery");
    fresh();
    wrong = true;
    CHECK(!init(1,15) && !owner.state.owned && owner.state.status == AV_AUDIO_MISMATCH &&
          owner.setup_bytes == 5 && transport.status == AV_VDP_OK && writes == 1 &&
          probes == 1 && !bad && released(NULL,0,true), "wrong channel");
    fresh();
    result = 0xff;
    CHECK(!init(1,15) && owner.reply == 0xff && owner.state.status == AV_AUDIO_REJECTED &&
          !owner.state.owned && released(NULL,0,true), "non-boolean rejection");
#ifdef AGONVEC_AUDIO_DIAGNOSTICS
    fresh();
    CHECK(init(2,15) && av_audio_external_idle_all(&owner) &&
          !av_audio_external_barrier(&owner), "queued barrier");
    reset_trace(false);
    CHECK(av_audio_external_send(&owner) && !bad, "unchecked");
    reset_trace(true);
    delay = 1;
    step = 60;
    CHECK(!av_audio_external_barrier(&owner) && !av_audio_external_query_status(&owner,0) &&
          owner.state.status == AV_AUDIO_TIMEOUT && transport.status == AV_VDP_OK &&
          writes == 1 && probes == 2 && !bad, "cursor timeout");
    reset_trace(false);
    CHECK(av_vdp_request_measured(&transport,&f) &&
          av_vdp_drain_measured(&transport,&f,&gate) == AV_VDP_READY &&
          !av_audio_external_ack_gp(&owner,&transport,AV_VDP_READY) &&
          owner.needs_barrier && owner.state.status == AV_AUDIO_TIMEOUT &&
          !av_audio_external_query_status(&owner,0) && writes == 1 && !probes &&
          released(NULL,2,true), "GP cannot repair cursor timeout");
#endif
    fresh();
    delay = 8193;
    CHECK(!init(2, 15) && owner.setup_bytes == 5 && transport.status == AV_VDP_OK &&
          owner.state.status == AV_AUDIO_TIMEOUT && probes == 8193 && !bad, "stalled");
    return NULL;
}

static const char *queue(void)
{
    fresh();
    av_vdp_fence f = {.start=0xfffffff0};
    uint32_t gate = 3;
    CHECK(av_vdp_request_measured(&transport,&f) && !init(2,15) && !owner.state.vdp &&
          writes == 1 && !probes && av_vdp_drain_measured(&transport,&f,&gate) == AV_VDP_READY &&
          f.end == gate, "pending setup");
    reset_trace(true);
    CHECK(init(2,15), "queue setup");
    reset_trace(false);
    f.start = 100;
    gate = 107;
    static const uint8_t rate[] = {23,0,133,0,13,1,1};
    CHECK(av_vdp_request_measured(&transport,&f) &&
          !av_audio_external_config(&owner,rate,7) && owner.setup_bytes == 56, "pending config");
#ifdef AGONVEC_AUDIO_DIAGNOSTICS
    CHECK(!av_audio_external_barrier(&owner) && !av_audio_external_query_status(&owner,0) &&
          !av_audio_external_query_idle(&owner,0) &&
          !av_audio_external_query_play(&owner,0,28,0,50), "pending query");
#endif
    static const uint8_t shot[] = {23,0,133,0,9,23,0,133,0,0,28,0,0,50,0};
    wire[15] = 0x5a;
    CHECK(av_audio_external_retrigger(&owner,0,28,0,50) && !av_audio_external_send(&owner) &&
          !av_audio_external_release(&owner) && writes == 1 && !probes && owner.state.used == 15 &&
          owner.state.owned == 2 && !memcmp(wire,shot,15) && transport.status == AV_VDP_PENDING &&
          transport.start == 100 && av_vdp_drain_measured(&transport,&f,&gate) == AV_VDP_READY &&
          f.end == 107 && transport.last == 19, "pending release");
    reset_trace(false);
    CHECK(av_audio_external_send(&owner) && av_audio_external_retrigger(&owner,0,28,0,50) &&
          av_audio_external_send(&owner) && av_audio_external_idle(&owner,0) &&
          av_audio_external_send(&owner) && av_audio_external_retrigger(&owner,0,28,0,50) &&
          av_audio_external_send(&owner) && !memcmp(data,shot,15) && !memcmp(data+15,shot,15) &&
          !memcmp(data+30,shot,5) && !memcmp(data+35,shot,15) && writes == 4 && size == 50 &&
          !bad && !probes, "retrigger");
    reset_trace(false);
    static const uint8_t motor[] = {23,0,133,1,0,10,31,0,255,255};
    static const uint8_t changes[] = {23,0,133,1,3,52,18,23,0,133,1,2,12};
    CHECK(av_audio_external_play(&owner,1,10,31,65535) &&
          !av_audio_external_retrigger(&owner,1,20,20,10) &&
          !av_audio_external_frequency(&owner,1,100) && !av_audio_external_volume(&owner,1,12) &&
          !av_audio_external_idle_all(&owner) && voices[1].frequency == 31 &&
          voices[1].level == 10 && voices[0].level == 128 && !writes && owner.state.used == 10 &&
          av_audio_external_send(&owner) && !memcmp(data,motor,10), "atomic");
    CHECK(av_audio_external_frequency(&owner,1,0x1234) && av_audio_external_volume(&owner,1,12) &&
          !av_audio_external_idle(&owner,1) && voices[1].level == 12 &&
          av_audio_external_send(&owner) && !memcmp(data+10,changes,13) &&
          av_audio_external_frequency(&owner,1,0x1234) && av_audio_external_volume(&owner,1,12) &&
          av_audio_external_send(&owner) && writes == 2 && size == 23 && !bad && !probes &&
          wire[15] == 0x5a, "changes");
    reset_trace(false);
    static const uint8_t twice[] = {23,0,133,1,9,23,0,133,1,9};
    CHECK(av_audio_external_play(&owner,1,10,31,65535) && owner.state.used == 10 &&
          av_audio_external_send(&owner) && av_audio_external_idle(&owner,1) &&
          av_audio_external_idle(&owner,1) && writes == 1 && av_audio_external_send(&owner) &&
          writes == 2 && size == 20 && !memcmp(data,motor,10) &&
          !memcmp(data+10,twice,10) && !bad && !probes, "bare play and repeated idle");
    CHECK(released(NULL,2,true), "small release");
    fresh();
    CHECK(init(14,144), "full setup");
    reset_trace(false);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(av_audio_external_retrigger(&owner,i,10,55,65535), "fill");
    CHECK(av_audio_external_play(&owner,8,10,44,65535) && owner.state.used == 130 &&
          !av_audio_external_retrigger(&owner,8,12,33,1) && owner.state.used == 130 &&
          av_audio_external_frequency(&owner,8,56) && av_audio_external_frequency(&owner,8,57) &&
          !av_audio_external_idle(&owner,8) && !writes && owner.state.used == 144 &&
          voices[8].level == 10 && wire[144] == 0xa5 && av_audio_external_send(&owner) &&
          writes == 1 && size == 144 && !bad && !probes, "exact span");
    return NULL;
}

#ifdef AGONVEC_AUDIO_DIAGNOSTICS
/* Z15a pair: the caller invalidates its recorded completion on a new send.
 * The transport cannot distinguish a stale READY from a fresh one. */
static bool pair_send(uint8_t *completion)
{
    if (!owner.state.used || !av_audio_external_send(&owner)) return false;
    *completion = AV_VDP_IDLE;
    return true;
}

static const char *pair(void)
{
    static const uint8_t motors[] = {23,0,133,0,0,12,59,0,255,255,
                                     23,0,133,1,0,10,71,0,255,255};
    static const uint8_t status[] = {23,0,133,0,1,23,0,133,1,1};
    static const uint8_t cursor[] = {23,0,0x82};
    uint8_t completion = AV_VDP_IDLE;
    fresh();
    CHECK(!av_audio_external_ack_gp(NULL,&transport,AV_VDP_READY) &&
          !av_audio_external_ack_gp(&owner,&transport,AV_VDP_READY), "no owner");
    CHECK(init(2,144) && writes == 10 && size == 56 && probes == 10 && !bad, "pair setup");
    reset_trace(false);
    CHECK(av_audio_external_idle_all(&owner) && pair_send(&completion) &&
          writes == 1 && size == 10 && !probes && !bad, "pair idle");
    reset_trace(true);
    result = 0;
    CHECK(av_audio_external_barrier(&owner) && !memcmp(data,cursor,3) &&
          av_audio_external_query_status(&owner,0) && !owner.reply &&
          av_audio_external_query_status(&owner,1) && !owner.reply &&
          writes == 3 && size == 13 && probes == 3 && !bad, "pair stopped");
    reset_trace(false);
    CHECK(av_audio_external_play(&owner,0,12,59,65535) &&
          av_audio_external_play(&owner,1,10,71,65535) && pair_send(&completion) &&
          !owner.state.used && writes == 1 && size == 20 && !memcmp(data,motors,20),
          "motor start");
    CHECK(!av_audio_external_ack_gp(&owner,&transport,completion) &&
          !av_audio_external_ack_gp(&owner,&transport,AV_VDP_ERROR) &&
          !av_audio_external_query_status(&owner,0), "unconfirmed GP");
    for (unsigned i = 0; i < 8; ++i) {
        av_vdp_fence f = {.start = 100 + i*8};
        uint32_t gate = f.start + 7;
        CHECK(av_vdp_request_measured(&transport,&f), "frame request");
        if (i == 1) {
            CHECK(!av_audio_external_ack_gp(&owner,&transport,completion) &&
                  owner.needs_barrier && transport.status == AV_VDP_PENDING &&
                  transport.start == f.start && !f.end, "pending frame");
        }
        completion = av_vdp_drain_measured(&transport,&f,&gate);
        CHECK(completion == AV_VDP_READY && f.end == gate, "frame completion");
    }
    CHECK(transport.status == AV_VDP_OK && transport.last == 25 &&
          writes == 9 && size == 52 && !bad && !probes, "pair warmup");
    reset_trace(true);
    av_vdp other = transport;
    uint8_t flags = vars.vdp_pflags;
    CHECK(!av_audio_external_ack_gp(&owner,&other,completion) &&
          !av_audio_external_ack_gp(&owner,NULL,completion) &&
          !av_audio_external_query_status(&owner,0) && owner.needs_barrier, "wrong transport");
    CHECK(av_audio_external_ack_gp(&owner,&transport,completion) && !owner.needs_barrier &&
          vars.vdp_pflags == flags && !writes && !probes && !owner.reply, "pair GP");
    result = 7;
    CHECK(av_audio_external_query_status(&owner,0) && owner.reply == 7 &&
          av_audio_external_query_status(&owner,1) && owner.reply == 7 &&
          writes == 2 && size == 10 && probes == 2 && !bad &&
          lengths[0] == 5 && lengths[1] == 5 && !memcmp(data,status,10), "running motors");

    reset_trace(false);
    CHECK(av_audio_external_idle_all(&owner) &&
          !av_audio_external_ack_gp(&owner,&transport,completion) && owner.state.used == 10 &&
          pair_send(&completion) && !av_audio_external_ack_gp(&owner,&transport,completion) &&
          owner.needs_barrier && !av_audio_external_query_status(&owner,0) &&
          writes == 1 && size == 10 && !probes && !bad, "stop invalidates GP");
    reset_trace(true);
    CHECK(av_audio_external_barrier(&owner) && !owner.needs_barrier &&
          writes == 1 && size == 3 && !memcmp(data,cursor,3) && probes == 1 && !bad,
          "stop cursor");
    reset_trace(false);
    CHECK(av_audio_external_idle_all(&owner) && pair_send(&completion), "final send");
    transport.status = AV_VDP_MISMATCH;
    CHECK(!av_audio_external_ack_gp(&owner,&transport,AV_VDP_READY) &&
          transport.status == AV_VDP_MISMATCH && owner.needs_barrier &&
          writes == 1 && !probes && released(NULL,2,false), "fatal GP");
    return NULL;
}
#endif

static const char *external_cases(void)
{
    const char *failure;
#ifdef AGONVEC_AUDIO_DIAGNOSTICS
    failure = pair();
    if (failure) return failure;
#endif
    for (unsigned i = 0; i < 4; ++i) {
        failure = profile(i & 1 ? 2 : 14, i >= 2);
        if (failure) return failure;
    }
    failure = faults();
    return failure ? failure : queue();
}
#undef CHECK
#endif
