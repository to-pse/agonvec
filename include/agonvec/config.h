/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_CONFIG_H
#define AGONVEC_CONFIG_H

#include <agonvec/env.h>

typedef enum { AV_ASPECT_UNSET, AV_ASPECT_4_3, AV_ASPECT_16_9 } av_aspect;
typedef enum { AV_PLATFORM_UNKNOWN, AV_PLATFORM_HARDWARE, AV_PLATFORM_EMULATOR } av_platform;
typedef enum { AV_EMULATOR_UNKNOWN, AV_EMULATOR_FAB } av_emulator;
typedef enum { AV_OS_UNKNOWN, AV_OS_LINUX, AV_OS_WINDOWS } av_host_os;
typedef enum { AV_ARCH_UNKNOWN, AV_ARCH_AARCH64, AV_ARCH_X86_64 } av_host_arch;

/* Zero means omitted. A parser must reject malformed arguments, never omit them. */
typedef struct {
    av_aspect aspect;
    av_platform platform;
    av_emulator emulator;
    av_host_os host_os;
    av_host_arch host_arch;
} av_config_cli;

/* A non-NULL profile disables environment settings even with no locks. */
typedef struct { av_aspect aspect; } av_config_profile;

typedef enum { AV_SOURCE_DEFAULT, AV_SOURCE_ENV, AV_SOURCE_CLI, AV_SOURCE_PROFILE } av_source;
typedef struct {
    av_source source;
    av_env_status status;
} av_origin;

typedef struct {
    struct { av_aspect value; av_origin origin; } aspect;
    struct { av_platform value; av_origin origin; } platform;
    struct { av_emulator value; av_origin origin; } emulator;
    struct { av_host_os value; av_origin origin; } host_os;
    struct { av_host_arch value; av_origin origin; } host_arch;
} av_config;

typedef enum {
    AV_CONFIG_OK, AV_CONFIG_BAD_ARGUMENT, AV_CONFIG_BAD_CLI,
    AV_CONFIG_BAD_PROFILE, AV_CONFIG_CONFLICT
} av_config_result;

/* out and cli are required. On failure no reads occur and out is unchanged. */
av_config_result av_config_resolve(av_config *out, const av_config_cli *cli,
                                   const av_config_profile *profile,
                                   av_env_read read, void *ctx);

#endif
