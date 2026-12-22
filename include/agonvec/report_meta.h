/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_REPORT_META_H
#define AGONVEC_REPORT_META_H

#include <agonvec/report_platform.h>

/* ASCII bytes excluding NUL; also checked by tools/report_build.py. */
#define AV_REPORT_BUILD_FLAGS_MAX 768

#define AV_REPORT_META_HEADER \
    "game_version,game_commit,game_dirty,agonvec_version,agonvec_commit,agonvec_dirty," \
    "runtime_version,runtime_commit,runtime_dirty,ez80math_version,ez80math_commit,ez80math_dirty," \
    "agondev_version,compiler_version,build_profile,optimization,build_flags,build_id,binary_bytes," \
    "platform,emulator,emulator_version,host_os,host_arch,mos_version,vdp_version,hardware_id," \
    "run_utc,platform_origin,emulator_origin,host_os_origin,host_arch_origin"

/* NULL denotes unknown; dirty is "0", "1" or NULL. */
typedef struct { const char *version, *commit, *dirty; } av_report_component;
typedef struct {
    av_report_component game, agonvec, runtime, ez80math;
    const char *agondev_version, *compiler_version, *build_profile, *optimization;
    const char *build_flags, *build_id;
    uint32_t binary_bytes; /* zero if not independently known */
} av_report_build;

typedef struct {
    char mos[33], vdp[33], emulator[33], hardware[33];
} av_report_env;

typedef struct {
    const av_report_build *build;
    const av_config *config;
    const av_report_env *env;
    const char *run_utc;
} av_report_meta;

/* Call once before measurement. No lookups during emission. */
void av_report_env_read(av_report_env *out, av_env_read read, void *ctx);
bool av_report_origin_emit(av_csv_writer *w, const av_origin *origin);
bool av_report_meta_emit(av_csv_writer *w, const av_report_meta *meta);

#endif
