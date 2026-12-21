/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_ENV_H
#define AGONVEC_ENV_H

#include <stddef.h>

typedef enum {
    AV_ENV_OK, AV_ENV_MISSING, AV_ENV_EMPTY, AV_ENV_TOO_LONG,
    AV_ENV_BAD_TYPE, AV_ENV_UNSUPPORTED, AV_ENV_ERROR,
    AV_ENV_INVALID, AV_ENV_SKIPPED  /* resolver only */
} av_env_status;

/* OK means a complete, nonempty string including its NUL fits in capacity.
 * The buffer is borrowed for this call only. Never report OK for a prefix. */
typedef av_env_status (*av_env_read)(void *ctx, const char *name,
                                    char *dst, size_t capacity);

#endif
