/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/mos_env.h>
#include <limits.h>
#include "mos_lookup.h"

enum { MOS_MISSING = 6, MOS_NO_MEMORY = 22, MOS_UNSUPPORTED = 23 };

static int literal_name(const char *name)
{
    if (!name || !*name) return 0;
    for (; *name; ++name) {
        unsigned char c = *name;
        if (c <= ' ' || c == 127 || c == '*' || c == '#') return 0;
    }
    return 1;
}

static unsigned char fold(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static int same_name(const char *a, const char *b)
{
    while (*a && fold(*a) == fold(*b)) {
        ++a;
        ++b;
    }
    return !*a && !*b;
}

static av_env_status read_string(const char *name, char *dst, int capacity)
{
    av_mos_readvar entry = NULL;
    uint8_t lookup = av_mos_lookup_readvar(&entry);
    if (lookup == MOS_UNSUPPORTED) return AV_ENV_UNSUPPORTED;
    if (lookup) return AV_ENV_ERROR;
    if (!entry) return AV_ENV_UNSUPPORTED;

    /* A raw integer write always occupies three bytes, even for smaller limits. */
    char scratch[3];
    char *value = capacity < 3 ? scratch : dst;
    int length = capacity < 3 ? 3 : capacity;
    char *actual = NULL;
    uint8_t type = 0;
    int rc = entry((char *)name, value, &actual, &length, &type);
    if (rc == MOS_MISSING) return AV_ENV_MISSING;
    if (rc == MOS_UNSUPPORTED) return AV_ENV_UNSUPPORTED;
    if (rc && rc != MOS_NO_MEMORY) return AV_ENV_ERROR;
    if (!actual) return AV_ENV_ERROR;
    /* MOS can return a sorted neighbour even on success or truncation. */
    if (!same_name(name, actual)) return AV_ENV_MISSING;
    if (type != 0) return AV_ENV_BAD_TYPE;
    if (length >= capacity) return AV_ENV_TOO_LONG;
    if (rc || length < 0) return AV_ENV_ERROR;
    if (!length) return AV_ENV_EMPTY;
    for (int i = 0; i < length; ++i)
        if (!value[i]) return AV_ENV_ERROR;
    if (value == scratch) dst[0] = scratch[0]; /* only one character can fit */
    dst[length] = '\0';
    return AV_ENV_OK;
}

av_env_status av_mos_env_read(void *ctx, const char *name, char *dst, size_t capacity)
{
    (void)ctx;
    if (!dst || !capacity) return AV_ENV_ERROR;
    av_env_status status = AV_ENV_ERROR;
    if (capacity <= INT_MAX && literal_name(name))
        status = read_string(name, dst, (int)capacity);
    if (status != AV_ENV_OK) dst[0] = '\0';
    return status;
}
