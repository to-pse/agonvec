/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/plot.h>
#include <agonvec/vdp.h>
#include <agon/mos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static SYSVAR vars;
static uint8_t bytes[sysvar_gp + 1], wire[UINT16_MAX + 32];
static size_t used, writes;
static size_t sizes[8];
static unsigned reads, reply_at;
static uint32_t step;
static bool point;
static const uint8_t *source;

uint8_t *mos_sysvars(void) { return bytes; }

/* During GP waits the only SDK structure access samples the clock. */
volatile SYSVAR *test_sysvars(void)
{
    if (++reads == reply_at) ++bytes[sysvar_gp];
    vars.time += step;
    return &vars;
}

void mos_puts(const char *data, size_t length, char delimiter)
{
    CHECK(length && length <= UINT16_MAX && !delimiter && length <= sizeof wire - used);
    if (source) CHECK((const uint8_t *)data == source);
    if (point && length == 3) {
        CHECK(!memcmp(data, (uint8_t[]){23, 0, 0xca}, 3));
        CHECK(vars.vdp_pflags == 0x1c); /* Clear point after the separate flush. */
    } else if (point) {
        CHECK(vars.vdp_pflags == 0x18);
        vars.vdp_pflags |= vdp_pflag_point;
    }
    memcpy(wire + used, data, length);
    used += length;
    if (writes < sizeof sizes / sizeof *sizes) sizes[writes] = length;
    ++writes;
}

static void setup(av_vdp *vdp, uint8_t gp)
{
    vars = (SYSVAR){0};
    bytes[sysvar_gp] = gp;
    used = writes = reads = reply_at = 0;
    step = 0;
    point = false;
    source = NULL;
    av_vdp_init(vdp);
}

static void spans(void)
{
    static uint8_t data[UINT16_MAX];
    av_vdp v;
    setup(&v, 0);
    CHECK(!av_vdp_send(NULL, data, 1) && !av_vdp_send(&v, NULL, 1));
    CHECK(!av_vdp_send(&v, data, 0) && !av_vdp_send(&v, data, 65536) &&
          !av_vdp_send(&v, data, SIZE_MAX) && !writes);
    for (size_t i = 0; i < sizeof data; ++i) data[i] = (uint8_t)i;
    static const size_t lengths[] = {1, 2, 255, 256, 4096, 20000, 32768, 65535};
    source = data;
    for (size_t i = 0; i < sizeof lengths / sizeof *lengths; ++i) {
        used = 0;
        CHECK(av_vdp_send(&v, data, lengths[i]) && used == lengths[i]);
        CHECK(!memcmp(data, wire, used) && writes == i + 1);
    }
    CHECK(av_vdp_drain(&v) && !reads && v.status == AV_VDP_OK);
}

static void early_flush(void)
{
    av_vdp v;
    setup(&v, 255);
    uint8_t data[12];
    av_plot_writer w;
    CHECK(av_plot_init(&w, data, sizeof data));
    CHECK(av_vdp_request(&v) && v.status == AV_VDP_PENDING && bytes[sysvar_gp] == 255);
    CHECK(!av_vdp_request(&v) && !av_vdp_send(&v, data, 0) &&
          v.status == AV_VDP_PENDING && writes == 1);
    CHECK(av_plot_line(&w, 0, 1, 2, 3, AV_PLOT_DIRECTED));
    CHECK(!av_plot_line(&w, 2, 3, 4, 5, AV_PLOT_DIRECTED));
    reply_at = reads + 2;
    source = data;
    CHECK(av_vdp_send(&v, w.data, av_plot_size(&w)) && v.status == AV_VDP_OK);
    CHECK(reads == reply_at + 1 && bytes[sysvar_gp] == 0);
    av_plot_reuse(&w);
    CHECK(av_plot_line(&w, 2, 3, 4, 5, AV_PLOT_DIRECTED) && av_plot_size(&w) == 6);
    CHECK(av_vdp_send(&v, w.data, av_plot_size(&w)));
    source = NULL;
    CHECK(av_vdp_send(&v, av_vdp_swap, sizeof av_vdp_swap));
    static const uint8_t expected[] = {
        23, 0, 0x80, 0, 25, 4, 0, 0, 1, 0, 25, 5, 2, 0, 3, 0,
        25, 5, 4, 0, 5, 0, 23, 0, 0xc3
    };
    CHECK(used == sizeof expected && !memcmp(wire, expected, used) && writes == 4);
    CHECK(av_vdp_request(&v) && wire[used - 1] == 1);
    ++bytes[sysvar_gp];
    CHECK(av_vdp_drain(&v) && av_vdp_drain(&v) && writes == 5);
}

static void failures(void)
{
    av_vdp v;
    setup(&v, 9);
    ++bytes[sysvar_gp];
    CHECK(!av_vdp_request(&v) && v.status == AV_VDP_MISMATCH && !writes);
    setup(&v, 9);
    CHECK(av_vdp_request(&v));
    bytes[sysvar_gp] = 11;
    CHECK(!av_vdp_send(&v, av_vdp_swap, 3) && v.status == AV_VDP_MISMATCH);
    bytes[sysvar_gp] = 10;
    CHECK(!av_vdp_request(&v) && !av_vdp_enter(&v) && !av_vdp_pixel(&v, true));
    CHECK(!av_vdp_drain(&v) && writes == 1);
    CHECK(!av_vdp_leave(&v) && v.status == AV_VDP_MISMATCH && writes == 2);
    CHECK(!memcmp(wire + 4, (uint8_t[]){22, 0, 23, 1, 1}, 5));

    setup(&v, 1);
    vars.time = AV_TICK_MAX - 100;
    CHECK(av_vdp_request(&v));
    ++bytes[sysvar_gp];
    vars.time = 18;
    CHECK(av_vdp_drain(&v));
    CHECK(av_vdp_request(&v));
    ++bytes[sysvar_gp];
    vars.time += 120;
    CHECK(!av_vdp_drain(&v) && v.status == AV_VDP_TIMEOUT && writes == 2);

    setup(&v, 3);
    CHECK(av_vdp_request(&v));
    CHECK(!av_vdp_send(&v, av_vdp_swap, 3) && v.status == AV_VDP_TIMEOUT);
    CHECK(reads == 1 + 8192 && writes == 1 && bytes[sysvar_gp] == 3);
    CHECK(!av_vdp_drain(&v) && !av_vdp_request(&v) && writes == 1);
}

static void boundaries(void)
{
    av_vdp v;
    setup(&v, 8);
    CHECK(av_vdp_enter(&v) && av_vdp_request(&v));
    ++bytes[sysvar_gp];
    vars.vdp_pflags = 0x1c;
    point = true;
    CHECK(av_vdp_pixel(&v, true) && av_vdp_pixel(&v, false));
    point = false;
    CHECK(av_vdp_request(&v));
    ++bytes[sysvar_gp];
    CHECK(av_vdp_leave(&v) && v.status == AV_VDP_OK);
    static const uint8_t expected[] = {
        22, 129, 23, 0, 0xc0, 0, 23, 1, 0, 23, 0, 0x80, 9,
        23, 0, 0xca, 23, 0, 0x84, 0, 0, 0, 0, 23, 0, 0x84, 0, 0, 0, 0,
        23, 0, 0x80, 10, 22, 0, 23, 1, 1
    };
    CHECK(used == sizeof expected && !memcmp(wire, expected, used));
    CHECK(writes == 6 && sizes[0] == 9 && sizes[5] == 5);
    CHECK(!av_vdp_pixel(&v, false) && v.status == AV_VDP_TIMEOUT);
    CHECK(vars.vdp_pflags == 0x18);
}

static void split_modes(void)
{
    av_vdp v;
    av_vdp_fence f = {100, 42};
    uint32_t gate = 101;
    setup(&v, 255);
    CHECK(av_vdp_enter_split(&v, 129) && av_vdp_request_measured(&v, &f));
    ++bytes[sysvar_gp]; /* Even a ready echo belongs to the measured drain. */
    CHECK(!av_vdp_enter_split(&v, 1) && !av_vdp_leave_split(&v, 0));
    CHECK(v.status == AV_VDP_PENDING && v.last == 255 && v.start == 100 &&
          writes == 4 && !reads && f.end == 42);
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_READY &&
          f.end == gate && v.last == 0);
    CHECK(av_vdp_leave_split(&v, 0) && v.status == AV_VDP_OK);
    static const uint8_t expected[] = {
        22, 129, 23, 0, 0xc0, 0, 23, 1, 0, 23, 0, 0x80, 0, 22, 0, 23, 1, 1
    };
    CHECK(!reads && writes == 6 && used == sizeof expected && !memcmp(wire, expected, used));
    CHECK(sizes[0] == 2 && sizes[1] == 4 && sizes[2] == 3 && sizes[3] == 4 &&
          sizes[4] == 2 && sizes[5] == 3);

    setup(&v, 1);
    CHECK(av_vdp_enter_split(&v, 3) && av_vdp_leave_split(&v, 2) &&
          writes == 5 && used == 14 && wire[1] == 3 && wire[10] == 2 && !reads);

    for (unsigned mismatch = 0; mismatch <= 1; ++mismatch) {
        setup(&v, 10);
        CHECK(av_vdp_request_measured(&v, &f));
        CHECK(!av_vdp_leave_split(&v, 0) && v.status == AV_VDP_PENDING && !reads);
        gate = vars.time = f.start + (mismatch ? 1 : 120);
        if (mismatch) bytes[sysvar_gp] = 12;
        CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_ERROR);
        uint8_t cause = mismatch ? AV_VDP_MISMATCH : AV_VDP_TIMEOUT;
        CHECK(v.status == cause && reads == mismatch && writes == 1);
        CHECK(!av_vdp_enter_split(&v, 129) && !av_vdp_leave_split(&v, 0));
        CHECK(!av_vdp_enter_split(&v, 129) && !av_vdp_request(&v) &&
              !av_vdp_send(&v, av_vdp_swap, 3));
        CHECK(v.status == cause && reads == mismatch && writes == 3 &&
              sizes[1] == 2 && sizes[2] == 3 && used == 9 &&
              !memcmp(wire + 4, (uint8_t[]){22, 0, 23, 1, 1}, 5));
    }
}

static void measured_gp(void)
{
    av_vdp v;
    setup(&v, 254);
    uint32_t gate = 0x81234567u;
    av_vdp_fence f = {gate, 42};
    vars.time = gate;
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_IDLE && f.end == 42);
    CHECK(av_vdp_request_measured(&v, &f) && v.status == AV_VDP_PENDING);
    CHECK(!av_vdp_request_measured(&v, &f) && !av_vdp_request(&v));
    CHECK(!av_vdp_pixel_measured(&v, true, &f) && v.status == AV_VDP_PENDING);
    CHECK(!reads && writes == 1 && wire[3] == 255);
    ++bytes[sysvar_gp];
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_READY);
    CHECK(f.end == gate && !reads && v.status == AV_VDP_OK);
    CHECK(av_vdp_drain_measured(&v, &f, NULL) == AV_VDP_IDLE && !reads);

    CHECK(av_vdp_request_measured(&v, &f) && !reads && wire[7] == 0);
    reply_at = 1;
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_BLOCKED);
    CHECK(f.end - gate == 0 && reads == 2 && bytes[sysvar_gp] == 0);

    CHECK(av_vdp_request_measured(&v, &f) && wire[11] == 1);
    vars.time = gate += 4;
    step = 2;
    reply_at = reads + 2;
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_BLOCKED);
    CHECK(f.end - gate == 6 && f.end - f.start == 10 && reads == reply_at + 1);

    /* A synchronous first hit still samples the actual receipt time. */
    f.start = av_vdp_now();
    unsigned before = reads;
    CHECK(av_vdp_request_measured(&v, &f) && reads == before);
    ++bytes[sysvar_gp];
    CHECK(av_vdp_drain_measured(&v, &f, NULL) == AV_VDP_READY);
    CHECK(f.end - f.start == 2 && reads == before + 1);
    CHECK(av_vdp_send(&v, av_vdp_swap, 3) && writes == 5);
}

static void measured_deadlines(void)
{
    av_vdp v;
    av_vdp_fence f = {UINT32_MAX - 100, 0};
    uint32_t gate = f.start + 119;
    setup(&v, 1);
    CHECK(av_vdp_request_measured(&v, &f));
    ++bytes[sysvar_gp];
    vars.time = gate + 1; /* A second timestamp would incorrectly time out. */
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_READY);
    CHECK(f.end == 18 && f.end - f.start == 119 && !reads);
    CHECK(av_vdp_request_measured(&v, &f));
    ++bytes[sysvar_gp];
    ++gate;
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_ERROR);
    CHECK(v.status == AV_VDP_TIMEOUT && f.end == gate && !reads);

    for (unsigned delta = 119; delta <= 120; ++delta) {
        /* Synchronous end, then async batch and end, across U32 wrap. */
        for (unsigned delayed = 0; delayed <= 1; ++delayed) {
            setup(&v, 1);
            gate = f.start + 117;
            CHECK(av_vdp_request_measured(&v, &f) && !reads);
            if (delayed) reply_at = 1;
            else ++bytes[sysvar_gp];
            vars.time = f.start + delta - 1 - delayed;
            step = 1;
            uint8_t result = av_vdp_drain_measured(&v, &f, delayed ? &gate : NULL);
            CHECK(reads == 1 + delayed && f.end - f.start == delta);
            if (delta == 119) {
                CHECK(result == (delayed ? AV_VDP_BLOCKED : AV_VDP_READY));
                CHECK(v.status == AV_VDP_OK);
            } else CHECK(result == AV_VDP_ERROR && v.status == AV_VDP_TIMEOUT);
        }
    }

    setup(&v, 1);
    CHECK(av_vdp_request_measured(&v, &f));
    vars.time = f.start + 120;
    reply_at = 1; /* Deadline reached at the batch, no further sample. */
    CHECK(av_vdp_drain_measured(&v, &f, NULL) == AV_VDP_ERROR);
    CHECK(v.status == AV_VDP_TIMEOUT && f.end == vars.time && reads == 1);

    setup(&v, 1);
    CHECK(av_vdp_request_measured(&v, &f));
    ++bytes[sysvar_gp];
    vars.time = f.start + 0x1000000u; /* Low 24 bits alone would accept. */
    CHECK(av_vdp_drain_measured(&v, &f, NULL) == AV_VDP_ERROR);
    CHECK(v.status == AV_VDP_TIMEOUT && f.end == vars.time && reads == 1);
}

static void measured_faults(void)
{
    av_vdp v;
    av_vdp_fence f = {7, 0};
    uint32_t gate = 8;
    setup(&v, 1);
    ++bytes[sysvar_gp];
    CHECK(!av_vdp_request_measured(&v, &f) && v.status == AV_VDP_MISMATCH);
    CHECK(!writes && !reads);
    setup(&v, 1);
    CHECK(av_vdp_request_measured(&v, &f));
    bytes[sysvar_gp] = 3;
    vars.time = 9;
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_ERROR);
    CHECK(v.status == AV_VDP_MISMATCH && f.end == 9 && reads == 1);
    bytes[sysvar_gp] = 2;
    CHECK(!av_vdp_send(&v, av_vdp_swap, 3) && !av_vdp_request_measured(&v, &f));
    CHECK(!av_vdp_pixel_measured(&v, true, &f) && !av_vdp_drain(&v));
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_ERROR);
    CHECK(v.status == AV_VDP_MISMATCH && f.end == 9 && reads == 1 && writes == 1);

    setup(&v, 1);
    vars.time = gate;
    CHECK(av_vdp_request_measured(&v, &f));
    CHECK(av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_ERROR);
    CHECK(v.status == AV_VDP_TIMEOUT && f.end == gate && reads == 8192);
    CHECK(!av_vdp_send(&v, av_vdp_swap, 3) && writes == 1);

    /* A legacy implicit drain still uses the stored low-word anchor. */
    setup(&v, 1);
    CHECK(av_vdp_request_measured(&v, &f));
    ++bytes[sysvar_gp];
    vars.time = f.start + 120;
    CHECK(!av_vdp_send(&v, av_vdp_swap, 3) && v.status == AV_VDP_TIMEOUT);
    CHECK(writes == 1 && reads == 1);
}

static void measured_pixel(void)
{
    static const uint8_t commands[] = {23, 0, 0xca, 23, 0, 0x84, 0, 0, 0, 0};
    av_vdp v;
    av_vdp_fence f = {UINT32_MAX - 60, 0};
    for (unsigned flush = 0; flush <= 1; ++flush) {
        setup(&v, 0);
        point = true;
        vars.vdp_pflags = 0x1c;
        vars.time = f.start + 119;
        CHECK(av_vdp_pixel_measured(&v, flush, &f) && f.end - f.start == 119);
        /* Two flag accesses (clear/address), one receipt sample. */
        CHECK(reads == 3 && v.status == AV_VDP_OK && vars.vdp_pflags == 0x1c);
        CHECK(writes == 1 + flush && used == (flush ? 10 : 7));
        CHECK(!memcmp(wire, commands + (flush ? 0 : 3), used));
    }
    setup(&v, 0);
    point = true;
    vars.vdp_pflags = 0x1c;
    vars.time = f.start + 120;
    CHECK(!av_vdp_pixel_measured(&v, true, &f) && v.status == AV_VDP_TIMEOUT);
    CHECK(f.end - f.start == 120 && reads == 3 && writes == 2);

    setup(&v, 0);
    vars.time = f.start;
    vars.vdp_pflags = 0x1c;
    CHECK(!av_vdp_pixel_measured(&v, false, &f) && v.status == AV_VDP_TIMEOUT);
    CHECK(vars.vdp_pflags == 0x18 && reads == 2 + 8192 && f.end == f.start);
    CHECK(!av_vdp_send(&v, av_vdp_swap, 3) && writes == 1);
}

int main(void)
{
    spans();
    early_flush();
    failures();
    boundaries();
    split_modes();
    measured_gp();
    measured_deadlines();
    measured_faults();
    measured_pixel();
    puts("vdp: OK");
    return 0;
}
