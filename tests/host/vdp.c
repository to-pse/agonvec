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
static unsigned reads, reply_at;
static bool point;
static const uint8_t *source;

uint8_t *mos_sysvars(void) { return bytes; }

/* During GP waits the only SDK structure access samples the clock. */
volatile SYSVAR *test_sysvars(void)
{
    if (++reads == reply_at) ++bytes[sysvar_gp];
    return &vars;
}

void mos_puts(const char *data, size_t length, char delimiter)
{
    CHECK(length && length <= UINT16_MAX && !delimiter && length <= sizeof wire - used);
    if (source) CHECK((const uint8_t *)data == source);
    if (point) {
        CHECK(vars.vdp_pflags == 0x18);
        vars.vdp_pflags |= vdp_pflag_point;
    }
    memcpy(wire + used, data, length);
    used += length;
    ++writes;
}

static void setup(av_vdp *vdp, uint8_t gp)
{
    vars = (SYSVAR){0};
    bytes[sysvar_gp] = gp;
    used = writes = reads = reply_at = 0;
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
    CHECK(!av_vdp_pixel(&v, false) && v.status == AV_VDP_TIMEOUT);
    CHECK(vars.vdp_pflags == 0x18);
}

int main(void)
{
    spans();
    early_flush();
    failures();
    boundaries();
    puts("vdp: OK");
    return 0;
}
