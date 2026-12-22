/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_RESIDENT_CASES_H
#define AGONVEC_TEST_RESIDENT_CASES_H

#include <agonvec/resident.h>
#include <string.h>

/* A three-slot VDP fixture crossing an ID high-byte boundary. Only model
 * the setup packets in this test. Store actual uploads for CALL expansion. */
enum { BASE = 0x44ff, ID_COUNT = 3 };
static uint8_t slot[ID_COUNT][96], cleared[ID_COUNT];
static int length[ID_COUNT];
static unsigned clears, polls, probes, writes, cursor, target, payload;
static bool refs, terminator, bad, drop_write, exclusive;
static const uint8_t *original;

static void reset_slots(void)
{
    for (unsigned i = 0; i < ID_COUNT; ++i) length[i] = -1;
    clears = polls = probes = writes = cursor = payload = 0;
    refs = terminator = bad = drop_write = exclusive = false;
    original = NULL;
}

static unsigned word(const uint8_t *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static bool record(const uint8_t *p, size_t n)
{
    ++writes;
    if (payload) {
        if (p != original || n != payload || n > sizeof slot[0]) return false;
        if (!drop_write) {
            memcpy(slot[target], p, n);
            length[target] = n;
        }
        payload = 0;
        return true;
    }
    if (refs) {
        if (!n || (n & 1)) return false;
        for (size_t i = 0; i < n; i += 2) {
            unsigned src = word(p + i) - BASE;
            if (src >= target || length[src] <= 0 ||
                (unsigned)(length[target] + length[src]) > sizeof slot[0]) return false;
            memcpy(slot[target] + length[target], slot[src], length[src]);
            length[target] += length[src];
        }
        refs = false;
        terminator = true;
        return true;
    }
    if (terminator) {
        terminator = false;
        return n == 2 && word(p) == 65535;
    }
    if (n == 1 && *p == 30) {
        cursor = 0;
        return true;
    }
    if (n == 6 && p[0] == 30 && p[1] == 23 && !p[2] && p[3] == 0x9b) {
        unsigned i = word(p + 4) - BASE;
        if (i >= ID_COUNT) return false;
        cursor = length[i] < 0 ? 0 : (unsigned)length[i];
        ++probes;
        return true;
    }
    if (n < 6 || p[0] != 23 || p[1] || p[2] != 0xa0) return false;
    target = word(p + 3) - BASE;
    if (target >= ID_COUNT) return false;
    if (p[5] == 3 && n == 8 && word(p + 6) == 1) {
        if (length[target] == -1) length[target] = 1;
        return true;
    }
    if (p[5] == 2 && n == 14 && !memcmp(p, p + 6, 5) && p[11] == 0) {
        if (!exclusive && length[target] != 1) return false;
        length[target] = -1;
        payload = word(p + 12);
        return payload != 0;
    }
    if (p[5] == 0x19 && n == 6 && length[target] == 1) {
        length[target] = 0;
        refs = true;
        return true;
    }
    if (p[5] == 2 && n == 6 && clears < ID_COUNT) {
        cleared[clears++] = target;
        length[target] = -1;
        return true;
    }
    return false;
}

/* Expand the actual CALLs in a mixed PLOT/CALL list. */
static bool equivalent(const av_plot_writer *calls, const av_plot_writer *direct)
{
    const uint8_t *q = direct->data;
    for (const uint8_t *p = calls->data; p < calls->next; p += 6) {
        const uint8_t *block = p;
        unsigned n = 6;
        if (*p == 23) {
            unsigned id = word(p + 3) - BASE;
            if (p[1] || p[2] != 0xa0 || p[5] != 1 || id >= ID_COUNT || length[id] <= 0)
                return false;
            block = slot[id];
            n = length[id];
        }
        if ((size_t)(direct->next - q) < n || memcmp(block, q, n)) return false;
        q += n;
    }
    return q == direct->next;
}

static const char *resident_cases(av_vdp *v)
{
#define REQUIRE(test, msg) do { if (!(test)) return msg; } while (0)
    static const uint8_t move[] = {25, 0, 3, 0, 4, 0};
    static const uint8_t draw[] = {25, 1, 5, 0, 254, 255};
    static const uint16_t ids[] = {BASE, BASE + 1, BASE + 1};
    av_resident bank = {0};
    av_plot_writer a, b;
    uint8_t calls[36], direct[60];
    reset_slots();
    REQUIRE(!av_resident_init(&bank, v, 65535, 1) && !av_resident_init(&bank, v, 65534, 2) &&
            !av_resident_init(&bank, v, BASE, 0) && !av_resident_init(&bank, v, BASE, 256) &&
            av_resident_init(&bank, v, BASE, 3), "range");
    REQUIRE(av_plot_init(&a, calls, sizeof calls) && av_plot_init(&b, direct, sizeof direct) &&
            !av_resident_upload(&bank, move, 0) && !av_resident_upload(&bank, NULL, 1) &&
            !av_resident_upload(&bank, move, AV_RESIDENT_MAX_BYTES + 1) &&
            !av_resident_view(&bank, ids, 3, 18) && !writes, "validation");
    original = move;
    REQUIRE(av_resident_upload(&bank, move, 6) && bank.owned == 1 &&
            !av_resident_init(&bank, v, BASE, 2) && !av_resident_call(&a, &bank, BASE) &&
            !av_resident_view(&bank, ids, 3, 18) && !polls, "partial");
    original = draw;
    REQUIRE(av_resident_upload(&bank, draw, 6) && av_resident_view(&bank, ids, 3, 18) &&
            bank.status == AV_RESIDENT_READY && bank.owned == 3 && !bad &&
            probes == 9 && polls == 1 && !terminator && !refs, "setup");
    unsigned setup_writes = writes;
    REQUIRE(!av_resident_call(&a, &bank, BASE - 1) && !av_resident_at(&a, &bank, BASE + 3, 0, 0),
            "foreign call");
    for (int x = -50; x <= 250; x += 300) {
        if (x < 0) {
            REQUIRE(av_plot_absolute(&a, AV_PLOT_MOVE, x, 256) &&
                    av_resident_call(&a, &bank, BASE + 2), "call");
        } else REQUIRE(av_resident_at(&a, &bank, BASE + 2, x, 256), "at");
        REQUIRE(!a.known && av_plot_relative(&a, AV_PLOT_DRAW, -1, 7) && !a.known,
                "unknown pen");
        REQUIRE(av_plot_absolute(&b, AV_PLOT_MOVE, x, 256) &&
                av_plot_relative(&b, AV_PLOT_MOVE, 3, 4) &&
                av_plot_relative(&b, AV_PLOT_DRAW, 5, -2) &&
                av_plot_relative(&b, AV_PLOT_DRAW, 5, -2) &&
                av_plot_relative(&b, AV_PLOT_DRAW, -1, 7) &&
                b.known && b.x == x + 12 && b.y == 263, "direct");
    }
    REQUIRE(equivalent(&a, &b) && writes == setup_writes && polls == 1, "expansion");
    REQUIRE(av_plot_init(&a, calls, 17) && av_plot_absolute(&a, AV_PLOT_MOVE, 1, 2), "bounds");
    memset(calls + 6, 0x77, 12);
    REQUIRE(!av_resident_at(&a, &bank, BASE, 4, 5) && av_plot_size(&a) == 6 &&
            a.known && a.x == 1 && a.y == 2, "atomic move");
    for (unsigned i = 6; i < 18; ++i) REQUIRE(calls[i] == 0x77, "guard");
    REQUIRE(av_resident_call(&a, &bank, BASE) && !av_resident_call(&a, &bank, BASE) &&
            av_plot_size(&a) == 12 && calls[12] == 0x77, "atomic call");
    REQUIRE(av_vdp_request(v) && av_resident_release(&bank) && !bank.owned &&
            !av_resident_call(&a, &bank, BASE) && av_resident_release(&bank) &&
            clears == 3 && cleared[0] == 2 && cleared[1] == 1 && !cleared[2] &&
            polls == 3 && !bad, "release");

    reset_slots();
    length[0] = 7;
    REQUIRE(av_resident_init(&bank, v, BASE, 1) && !av_resident_upload(&bank, draw, 6) &&
            !bank.owned && av_resident_release(&bank) && !cursor && !clears && !bad &&
            length[0] == 7 && bank.status == AV_RESIDENT_EMPTY, "first busy");
    for (int busy = 0; busy <= 1; ++busy) {
        reset_slots();
        length[1] = busy;  /* Foreign buffer, even if empty. */
        original = move;
        REQUIRE(av_resident_init(&bank, v, BASE, 2) && av_resident_upload(&bank, move, 6) &&
                !av_resident_upload(&bank, move, 6) && bank.status == AV_RESIDENT_BUSY &&
                bank.owned == 1 && av_resident_release(&bank) && clears == 1 &&
                !cleared[0] && length[1] == busy && !cursor && !bad, "busy");
    }
    reset_slots();
    drop_write = true;
    original = draw;
    REQUIRE(av_resident_init(&bank, v, BASE, 1) && !av_resident_upload(&bank, draw, 6) &&
            bank.status == AV_RESIDENT_VERIFY && !av_resident_call(&a, &bank, BASE) &&
            av_resident_release(&bank) && clears == 1 && !bad, "failed upload");

    reset_slots();
    exclusive = true;
    REQUIRE(!av_resident_init_exclusive(&bank, v, 65535, 1) &&
            !av_resident_init_exclusive(&bank, v, 65534, 2) &&
            !av_resident_init_exclusive(&bank, v, BASE, 0) &&
            !av_resident_init_exclusive(&bank, v, BASE, 256) &&
            av_resident_init_exclusive(&bank, v, 65280, 255) &&
            bank.status == AV_RESIDENT_LOADING_EXCLUSIVE && !writes && !polls, "exclusive range");
    REQUIRE(av_vdp_request(v) && av_resident_release(&bank) &&
            bank.status == AV_RESIDENT_EMPTY && !writes && polls == 2, "empty prefix");

    reset_slots();
    exclusive = true;
    length[0] = 7;
    length[1] = 0;
    length[2] = 9;
    av_plot_reset(&a);
    original = move;
    REQUIRE(av_resident_init_exclusive(&bank, v, BASE, 3) &&
            !av_resident_upload(&bank, NULL, 6) && !av_resident_upload(&bank, move, 0) &&
            !av_resident_upload(&bank, move, AV_RESIDENT_MAX_BYTES + 1) &&
            !writes && !polls && av_resident_upload(&bank, move, 6) &&
            length[0] == 6 && !memcmp(slot[0], move, 6), "overwrite");
    REQUIRE(!av_resident_view(&bank, ids, 1, 6) && !av_resident_init(&bank, v, BASE, 1) &&
            !av_resident_call(&a, &bank, BASE) && !av_resident_at(&a, &bank, BASE, 1, 2) &&
            !av_plot_size(&a) && bank.owned == 1 && writes == 2 && !polls, "exclusive partial");
    original = draw;
    REQUIRE(av_resident_upload(&bank, draw, 6) && !av_resident_upload(&bank, draw, 0) &&
            bank.owned == 2 && bank.status == AV_RESIDENT_LOADING_EXCLUSIVE &&
            writes == 4 && !probes && !polls, "local failure");
    REQUIRE(av_resident_release(&bank) && av_resident_release(&bank) &&
            bank.status == AV_RESIDENT_EMPTY && !bank.owned && writes == 6 && polls == 1 &&
            clears == 2 && cleared[0] == 1 && !cleared[1] && length[2] == 9 && !bad,
            "exclusive cleanup");

    reset_slots();
    exclusive = true;
    original = draw;
    REQUIRE(av_resident_init_exclusive(&bank, v, BASE, 2) &&
            av_resident_upload(&bank, draw, 6) && av_resident_upload(&bank, draw, 6) &&
            bank.status == AV_RESIDENT_READY && bank.owned == 2 &&
            !av_resident_upload(&bank, draw, 6) && av_resident_at(&a, &bank, BASE + 1, 3, 4) &&
            av_plot_size(&a) == 12 && calls[0] == 25 && calls[1] == 4 &&
            !memcmp(calls + 2, move + 2, 4) && word(calls + 9) == BASE + 1 &&
            writes == 4 && polls == 1 && !probes && !bad, "exclusive ready");
    REQUIRE(av_resident_release(&bank) && !av_resident_call(&a, &bank, BASE) &&
            writes == 6 && polls == 2 && cleared[0] == 1 && !cleared[1] && !bad, "exclusive release");
    /* A GP cannot detect a lost WRITE. The checked case above can. */
    reset_slots();
    exclusive = drop_write = true;
    original = draw;
    REQUIRE(av_resident_init_exclusive(&bank, v, BASE, 1) && av_resident_upload(&bank, draw, 6) &&
            length[0] == -1 && bank.status == AV_RESIDENT_READY && av_resident_release(&bank) &&
            polls == 2 && writes == 3 && !bad, "progress only");
    return NULL;
#undef REQUIRE
}

#endif
