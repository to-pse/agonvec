/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_RESIDENT_GROUP_CASES_H
#define AGONVEC_TEST_RESIDENT_GROUP_CASES_H

#include <agonvec/resident_group.h>
#include <agon/mos.h>
#include <string.h>

/* Each entry is one expected MOS call. Compare generated control bytes
 * by value, borrowed blocks by address, and inject replies at the query. */
static SYSVAR vars;
static volatile uint8_t echo;
static av_vdp v;
static struct packet {
    uint8_t bytes[8];
    const uint8_t *original;
    size_t size;
    unsigned cursor;
    uint8_t fault;
} queue[48];
static unsigned head, tail, calls, total, probes, points, polls;
static bool bad;

static void expect(const uint8_t *bytes, size_t size)
{
    struct packet *p = &queue[tail++];
    p->original = NULL;
    p->size = size;
    p->cursor = p->fault = 0;
    if (bytes) memcpy(p->bytes, bytes, size);
}

static void borrow(const uint8_t *p, size_t size)
{
    expect(NULL, size);
    queue[tail - 1].original = p;
}

static bool done(void)
{
    if (bad || head != tail) return false;
    head = tail = 0;
    return true;
}

static void record(const char *data, size_t n, char delimiter)
{
    ++calls;
    total += n;
    if (delimiter || head == tail) {
        bad = true;
        return;
    }
    struct packet *p = &queue[head++];
    if (n != p->size || (p->original ? (const char *)p->original != data :
                         memcmp(data, p->bytes, n) != 0)) {
        bad = true;
        return;
    }
    if (p->fault && n != 3) v.status = p->fault;
    if (p->original) return;
    if (n == 3 && p->bytes[2] == 0x82) {
        ++probes;
        if (vars.vdp_pflags & vdp_pflag_cursor) bad = true;
        if (p->fault) vars.time += 120; /* Late reply to an actual bounded query. */
        vars.cursorX = p->cursor % 80;
        vars.cursorY = p->cursor / 80;
        vars.vdp_pflags |= vdp_pflag_cursor;
    } else if (n == 7) {
        ++points;
        if (vars.vdp_pflags & vdp_pflag_point) bad = true;
        vars.vdp_pflags |= vdp_pflag_point;
    } else if (n == 4) {
        ++polls;
        echo = p->bytes[3];
    }
}

static void probe(unsigned id, unsigned length)
{
    expect((uint8_t[]){30, 23, 0, 0x9b, id, id >> 8}, 6);
    expect((uint8_t[]){23, 0, 0x82}, 3);
    queue[tail - 1].cursor = length;
}

static void claim(unsigned id, unsigned marker)
{
    probe(id, 0);
    expect((uint8_t[]){23, 0, 0xa0, id, id >> 8, 3, 1, 0}, 8);
    probe(id, marker);
}

static void home(void) { expect((uint8_t[]){30}, 1); }
static void clear(unsigned id) { expect((uint8_t[]){23, 0, 0xa0, id, id >> 8, 2}, 6); }

static bool pixel(void)
{
    expect((uint8_t[]){23, 0, 0xca}, 3);
    expect((uint8_t[]){23, 0, 0x84, 0, 0, 0, 0}, 7);
    av_vdp_fence f = {UINT32_MAX - 2, 0};
    vars.time = 3;
    return av_vdp_pixel_measured(&v, true, &f) && f.end - f.start == 6 && done();
}

#define CHECK(test, message) do { if (!(test)) return message; } while (0)
#define RANGE(start, n, kind) {start, n, kind, 0, 0}
#define WRITE(id, n) 23,0,0xa0,id,0x5a,2,23,0,0xa0,id,0x5a,0,(n)&255,(n)>>8

static const char *models(void)
{
    av_resident_group g = {0};
    av_resident_range ranges[] = {
        RANGE(0x5a50, 10, AV_RESIDENT_SOURCE), RANGE(0x5a79, 1, AV_RESIDENT_CHECKED),
        RANGE(0x5a7a, 7, AV_RESIDENT_CHECKED), RANGE(0x5a83, 9, AV_RESIDENT_CHECKED),
        RANGE(0x5a8c, 20, AV_RESIDENT_SOURCE), RANGE(0x5aa0, 10, AV_RESIDENT_CHECKED)
    };
    CHECK(av_resident_group_init(&g, &v, ranges, 6) &&
          !av_resident_group_init(&g, &v, ranges, 6) &&
          !av_resident_group_claim(&g, 0x5a81) && !av_resident_group_claim(&g, 0x5a82) &&
          !av_resident_group_claim(&g, 0x5a51) && done(), "plan");
    uint8_t xy[64] = {23,0,0xa0,0xa0,0x5a,0x19};
    for (unsigned i = 0; i < 28; ++i) {
        unsigned id = i < 8 ? 0x5a50 + i : 0x5a8c + i - 8;
        xy[6 + 2*i] = id;
        xy[7 + 2*i] = id >> 8;
        uint8_t point[] = {WRITE(id & 255, 4),0,0,0,0};
        claim(id, 1);
        home();
        borrow(point, 18);
        CHECK(av_resident_group_claim(&g, id) && av_resident_group_home(&g) &&
              av_resident_group_write(&g, id, point, 18) &&
              !av_resident_group_write(&g, id, point, 18) && done(), "XY source");
    }
    CHECK(calls == 28*7 && total == 28*45 && probes == 56 && !polls, "XY packets");
    xy[62] = xy[63] = 255;
    claim(0x5aa0, 1);
    home();
    CHECK(av_resident_group_claim(&g, 0x5aa0) && av_resident_group_home(&g) && done(), "view claim");
    xy[6] = 0x81;
    CHECK(!av_resident_group_view(&g, 0x5aa0, xy, 64), "foreign ref");
    xy[6] = 0x58;
    CHECK(!av_resident_group_view(&g, 0x5aa0, xy, 64), "future ref");
    claim(0x5a58, 1);
    home();
    CHECK(av_resident_group_claim(&g, 0x5a58) && av_resident_group_home(&g) &&
          !av_resident_group_view(&g, 0x5aa0, xy, 64) && done(), "marker ref");
    uint8_t move[] = {WRITE(0x58, 2),25,4};
    borrow(move, 16);
    CHECK(av_resident_group_write(&g, 0x5a58, move, 16), "prefix");
    xy[6] = xy[7] = 255;
    CHECK(!av_resident_group_view(&g, 0x5aa0, xy, 64), "early end");
    xy[6] = 0x50;
    xy[7] = 0x5a;
    xy[3] = 0x82;
    CHECK(!av_resident_group_view(&g, 0x5aa0, xy, 64), "view ID");
    xy[3] = 0xa0;
    CHECK(!av_resident_group_view(&g, 0x5aa0, xy, 63) &&
          !av_resident_group_view(&g, 0x5aa0, xy, 62) && done(), "terminator");
    borrow(xy, 64);
    probe(0x5aa0, 112);
    home();
    CHECK(av_resident_group_view(&g, 0x5aa0, xy, 64) &&
          av_resident_group_verify(&g, 0x5aa0, 112) && av_resident_group_home(&g) &&
          pixel() && points == 1 && probes == 61 && !polls, "shared fence");

    uint8_t page[] = {WRITE(0x79, 6)}, data[] = {25,4,0,0,0,0};
    for (unsigned i = 0; i < 2; ++i) {
        if (!i) {
            claim(0x5a79, 1);
            home();
            CHECK(av_resident_group_claim(&g, 0x5a79) && av_resident_group_home(&g), "late");
        }
        data[2] = i;
        borrow(page, 14);
        borrow(data, 6);
        probe(0x5a79, 6);
        home();
        CHECK(!av_resident_group_claim(&g, 0x5a79) &&
              av_resident_group_write_spans(&g, 0x5a79, NULL, page, data, 6) &&
              av_resident_group_verify(&g, 0x5a79, 6) && av_resident_group_home(&g) &&
              done() && points == 1 && !polls, "replace");
    }
    CHECK(probes == 65 && !av_resident_group_clear(&g, 0x5a50) &&
          !av_resident_group_clear(&g, 0x5a82) && done(), "protected");
    xy[6] = 0x79;
    CHECK(!av_resident_group_view(&g, 0x5aa0, xy, 64) && done(), "mutable source");
    for (unsigned id = 0x5aa0; id >= 0x5a8c; --id) clear(id);
    clear(0x5a79);
    for (unsigned id = 0x5a58; id >= 0x5a50; --id) clear(id);
    CHECK(av_resident_group_release(&g) && pixel() && points == 2 && !polls &&
          av_resident_group_release(&g) && done(), "reverse release");
    return NULL;
}

static uint8_t replay[20000];
static const uint8_t erase[] = {23,0,0xa0,0x41,0x5a,2};
static const uint8_t header[] = {23,0,0xa0,0x41,0x5a,0,0x20,0x4e};

static bool upload(av_resident_group *g)
{
    return av_resident_group_write_spans(g, 0x5a41, erase, header, replay, sizeof replay);
}

static const char *large(void)
{
    av_resident_group g = {0};
    av_resident_range r = RANGE(0x5a41, 1, AV_RESIDENT_CHECKED);
    unsigned start = total;
    claim(0x5a41, 1);
    home();
    CHECK(av_resident_group_init(&g, &v, &r, 1) && !upload(&g) &&
          av_resident_group_claim(&g, 0x5a41) && av_resident_group_home(&g) && done(), "replay");
    uint8_t wrong[] = {WRITE(0x41, 1),42};
    for (unsigned i = 0; i < 14; ++i) {
        wrong[i] ^= 1;
        CHECK(!av_resident_group_write(&g, 0x5a41, wrong, 15) &&
              !av_resident_group_write_spans(&g, 0x5a41, wrong, wrong+6, wrong+14, 1), "forged");
        wrong[i] ^= 1;
    }
    CHECK(!av_resident_group_write(&g, 0x5a41, wrong, 14) &&
          !av_resident_group_write(&g, 0x5a41, wrong, 65536) &&
          !av_resident_group_write_spans(&g, 0x5a41, erase, header, replay, 19999) &&
          !av_resident_group_write_spans(&g, 0x5a41, erase, header, replay, 65536) && done(),
          "packet lengths");
    borrow(erase, 6);
    borrow(header, 8);
    borrow(replay, sizeof replay);
    CHECK(upload(&g) && !av_resident_group_verify(&g, 0x5a41, 4720) &&
          !av_resident_group_verify(&g, 0x5a41, sizeof replay) &&
          pixel() && total - start == 20051, "replay spans");
    clear(0x5a41);
    CHECK(av_resident_group_release(&g) && pixel(), "replay exit");
    r.mode = AV_RESIDENT_EXCLUSIVE;
    CHECK(av_resident_group_init(&g, &v, &r, 1) && !av_resident_group_claim(&g, 0x5a41),
          "exclusive");
    borrow(erase, 6);
    borrow(header, 8);
    borrow(replay, sizeof replay);
    clear(0x5a41);
    CHECK(upload(&g) && !av_resident_group_verify(&g, 0x5a41, 1) &&
          av_resident_group_clear(&g, 0x5a41) && !upload(&g) &&
          av_resident_group_release(&g) && !polls && done(), "exclusive clear");
    return NULL;
}

static const char *failure_cases(void)
{
    enum { OCCUPIED, EMPTY_FOREIGN, LATE_CLAIM, HEADER_FAULT, VIEW_FAULT,
           WRONG_LENGTH, RELEASE_FAULT, BAD_ECHO, EXCLUSIVE_FAULT, CASES };
    av_resident_group g = {0};
    av_resident_range ranges[] = {RANGE(0x5a41, 1, AV_RESIDENT_SOURCE),
                                  RANGE(0x5a79, 1, AV_RESIDENT_CHECKED)};
    uint8_t data[] = {WRITE(0x41, 1),42};
    uint8_t view[] = {23,0,0xa0,0x79,0x5a,0x19,0x41,0x5a,255,255};
    ranges[1].first = 0x5a41;
    CHECK(!av_resident_group_init(&g, &v, ranges, 2), "overlap");
    ranges[1].first = 65535;
    CHECK(!av_resident_group_init(&g, &v, ranges, 2), "global clear");
    ranges[1].first = 0x5a79;
    for (unsigned i = 0; i < CASES; ++i) {
        v = (av_vdp){&echo, 0, echo, AV_VDP_OK};
        g = (av_resident_group){0};
        if (i == EXCLUSIVE_FAULT) {
            ranges[0].mode = AV_RESIDENT_EXCLUSIVE;
            borrow(erase, 6);
            borrow(header, 8);
            queue[tail-1].fault = AV_VDP_TIMEOUT;
            CHECK(av_resident_group_init(&g, &v, ranges, 2) && !upload(&g) &&
                  av_resident_group_emergency(&g) && done(), "incomplete exclusive");
            continue;
        }
        CHECK(av_resident_group_init(&g, &v, ranges, 2) &&
              !av_resident_group_emergency(&g), "new fixture");
        claim(0x5a41, 1);
        CHECK(av_resident_group_claim(&g, 0x5a41) && done(), "partial");
        if (i == OCCUPIED) {
            av_vdp_fence f = {UINT32_MAX - 2, 17};
            uint32_t gate = 3;
            expect((uint8_t[]){23,0,0x80,echo+1}, 4);
            CHECK(av_vdp_request_measured(&v, &f) && done() &&
                  !av_resident_group_home(&g) && !av_resident_group_claim(&g, 0x5a79) &&
                  !av_resident_group_write(&g, 0x5a41, data, 15) && !upload(&g) &&
                  !av_resident_group_release(&g) && !av_resident_group_emergency(&g) &&
                  v.status == AV_VDP_PENDING && f.end == 17 && done() &&
                  av_vdp_drain_measured(&v, &f, &gate) == AV_VDP_READY && f.end == gate &&
                  polls == 1, "measured pending");
        }
        if (i == HEADER_FAULT) {
            borrow(erase, 6);
            borrow(header, 8);
            queue[tail-1].fault = AV_VDP_TIMEOUT;
            CHECK(!upload(&g) && done(), "failed payload");
        } else {
            borrow(data, 15);
            CHECK(av_resident_group_write(&g, 0x5a41, data, 15) && done(), "first");
            if (i == OCCUPIED) {
                probe(0x5a79, 7);
            } else {
                claim(0x5a79, i != EMPTY_FOREIGN);
                if (i == LATE_CLAIM) queue[tail-1].fault = AV_VDP_TIMEOUT;
            }
            CHECK(av_resident_group_claim(&g, 0x5a79) == (i >= VIEW_FAULT) && done(), "second");
        }
        if (i == OCCUPIED || i == EMPTY_FOREIGN) {
            home();
            clear(0x5a41);
            CHECK(g.status == AV_RESIDENT_BUSY && av_resident_group_home(&g) &&
                  av_resident_group_release(&g) && done(), "foreign survives");
            continue;
        }
        if (i >= VIEW_FAULT) {
            borrow(view, 10);
            if (i == VIEW_FAULT) queue[tail-1].fault = AV_VDP_TIMEOUT;
            CHECK(av_resident_group_view(&g, 0x5a79, view, 10) == (i != VIEW_FAULT) && done(), "ref");
        }
        if (i == WRONG_LENGTH) {
            probe(0x5a79, 0);
            clear(0x5a79);
            clear(0x5a41);
            CHECK(!av_resident_group_verify(&g, 0x5a79, 1) && g.status == AV_RESIDENT_VERIFY &&
                  !av_resident_group_view(&g, 0x5a79, view, 10) &&
                  av_resident_group_release(&g) && done(), "bad length");
            continue;
        }
        if (i == RELEASE_FAULT) {
            clear(0x5a79);
            queue[tail-1].fault = AV_VDP_MISMATCH;
            CHECK(!av_resident_group_release(&g) && done(), "release fault");
        }
        if (i == BAD_ECHO) {
            ++echo;
            CHECK(!av_vdp_request(&v) && v.status == AV_VDP_MISMATCH, "echo mismatch");
        }
        if (i == VIEW_FAULT || i == BAD_ECHO) clear(0x5a79);
        clear(0x5a41);
        CHECK(!av_resident_group_release(&g) && av_resident_group_emergency(&g) &&
              !av_resident_group_home(&g) && !av_resident_group_release(&g) &&
              !av_resident_group_init(&g, &v, ranges, 2) && !av_vdp_send(&v, data, 15) &&
              v.status == (i >= RELEASE_FAULT ? AV_VDP_MISMATCH : AV_VDP_TIMEOUT) &&
              g.status == AV_RESIDENT_TRANSPORT && done(), "fatal clear");
    }
    return NULL;
}

static const char *group_cases(void)
{
    v = (av_vdp){&echo, 0, echo, AV_VDP_OK};
    const char *failure = models();
    if (!failure) failure = large();
    if (!failure) failure = failure_cases();
    return failure;
}

#endif
