/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/mos_env.h>
#include "../../src/mos_lookup.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static struct {
    uint8_t lookup, type;
    int null_entry, rc, length;
    char *actual;
    const char *text;
} reply;
static unsigned lookups, reads;

/* Deliberately omit the terminator, even when space remains. */
static int fake_read(char *name, void *value, char **actual, int *length, uint8_t *type)
{
    ++reads;
    CHECK(!strcmp(name, "Custom$Key"));
    CHECK(!*actual && *type == 0 && *length >= 3);
    size_t n = strlen(reply.text);
    if (reply.type == 1) memset(value, 0x42, 3);
    else memcpy(value, reply.text, n < (size_t)*length ? n : (size_t)*length);
    *actual = reply.actual;
    *length = reply.length;
    *type = reply.type;
    return reply.rc;
}

uint8_t av_mos_lookup_readvar(av_mos_readvar *entry)
{
    ++lookups;
    *entry = reply.null_entry ? NULL : fake_read;
    return reply.lookup;
}

static void expect(size_t cap, av_env_status expected)
{
    unsigned char data[40];
    memset(data, 0xA5, sizeof data);
    char *dst = (char *)data + 1;
    lookups = reads = 0;
    CHECK(av_mos_env_read(NULL, "Custom$Key", dst, cap) == expected);
    CHECK(lookups == 1 && reads == (unsigned)(!reply.lookup && !reply.null_entry));
    CHECK(data[0] == 0xA5);
    for (size_t i = cap + 1; i < sizeof data; ++i) CHECK(data[i] == 0xA5);
    if (expected == AV_ENV_OK) {
        CHECK(strlen(reply.text) < cap);
        CHECK(!memcmp(dst, reply.text, strlen(reply.text) + 1));
    } else CHECK(!dst[0]);
}

int main(void)
{
    const char *bad[] = {NULL, "", "A*", "B#c", "a b", "a\t", "\x7f"};
    char buf[5];
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        strcpy(buf, "16:9");
        CHECK(av_mos_env_read(NULL, bad[i], buf, sizeof buf) == AV_ENV_ERROR);
        CHECK(!buf[0]);
    }
    buf[0] = 'x';
    CHECK(av_mos_env_read(NULL, "Custom$Key", buf, 0) == AV_ENV_ERROR && buf[0] == 'x');
    CHECK(av_mos_env_read(NULL, "Custom$Key", NULL, 3) == AV_ENV_ERROR);
    CHECK(av_mos_env_read(NULL, "Custom$Key", buf, (size_t)INT_MAX + 1) == AV_ENV_ERROR);
    CHECK(!buf[0] && !lookups && !reads);

    reply.actual = "cUSTOM$kEY";
    reply.text = "16:9";
    reply.length = 4;
    reply.lookup = 19; /* non-null address on lookup error must not be called */
    expect(5, AV_ENV_ERROR);
    reply.lookup = 23;
    expect(5, AV_ENV_UNSUPPORTED);
    reply.lookup = 0;
    reply.null_entry = 1;
    expect(5, AV_ENV_UNSUPPORTED);
    reply.null_entry = 0;
    expect(5, AV_ENV_OK);
    expect(4, AV_ENV_TOO_LONG);
    reply.rc = 22;
    expect(3, AV_ENV_TOO_LONG);
    expect(5, AV_ENV_ERROR);
    reply.actual = "Custom$KeyExtra";
    expect(3, AV_ENV_MISSING);
    reply.rc = 0;
    expect(5, AV_ENV_MISSING);
    reply.actual = "Custom$Ke";
    reply.text = "nope";
    expect(5, AV_ENV_MISSING);
    reply.actual = NULL;
    expect(5, AV_ENV_ERROR);
    reply.rc = 6;
    expect(5, AV_ENV_MISSING);
    reply.actual = "Custom$Key";
    reply.rc = 23;
    expect(5, AV_ENV_UNSUPPORTED);
    reply.rc = 2;
    expect(5, AV_ENV_ERROR);
    reply.rc = 0;
    reply.length = -1;
    expect(5, AV_ENV_ERROR);
    reply.length = 0;
    reply.text = "";
    expect(1, AV_ENV_EMPTY);
    reply.length = 3;
    reply.type = 1;
    for (size_t cap = 1; cap <= 4; ++cap) expect(cap, AV_ENV_BAD_TYPE);
    reply.text = "fab";
    reply.type = 2;
    expect(4, AV_ENV_BAD_TYPE);
    reply.type = 16;
    expect(4, AV_ENV_BAD_TYPE);
    reply.type = 0;
    reply.text = "x";
    reply.length = 1;
    expect(1, AV_ENV_TOO_LONG);
    expect(2, AV_ENV_OK);
    reply.text = "0123456789abcdefghij";
    reply.length = 20;
    expect(21, AV_ENV_OK);
    puts("mos_env: OK");
    return 0;
}
