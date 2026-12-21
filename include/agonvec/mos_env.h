/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_MOS_ENV_H
#define AGONVEC_MOS_ENV_H

#include <agonvec/env.h>

/* MOS 3.0+, ADL. ctx is unused. Supply a literal name and a separate buffer.
 * Capacity includes NUL. On failure a writable nonempty buffer starts with NUL. */
av_env_status av_mos_env_read(void *ctx, const char *name, char *dst, size_t capacity);

#endif
