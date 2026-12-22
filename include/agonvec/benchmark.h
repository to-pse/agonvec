/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_BENCHMARK_H
#define AGONVEC_BENCHMARK_H

#ifndef AGONVEC_BENCHMARK
#error "Select the agonvec benchmark module with CONFIG=development"
#endif

#include <agonvec/cli.h>
#include <stdbool.h>

enum { AV_BENCHMARK_STEPS = 1, AV_BENCHMARK_SEED = 2 };

typedef struct {
    const char *name;
    uint16_t id;
    uint32_t steps;     /* zero = no step budget */
    uint16_t seed;      /* zero = no seed */
    bool reference;
    uint8_t overrides;  /* permitted AV_BENCHMARK_* bits */
} av_benchmark_profile;

/* Zero before parsing. Pass as CLI context or its first member. */
typedef struct {
    const char *name;   /* borrowed from argv; NULL selects the default */
    uint32_t steps;
    bool requested;
} av_benchmark_cli;

extern const av_cli_option av_cli_benchmark, av_cli_benchmark_steps;

typedef struct {
    const av_benchmark_profile *profile; /* NULL for normal play */
    uint32_t steps;
    uint16_t seed;
    bool modified;
    bool reference;    /* reference profile with unchanged parameters */
} av_benchmark_result;

typedef enum {
    AV_BENCHMARK_OK, AV_BENCHMARK_BAD_ARGUMENT, AV_BENCHMARK_BAD_PROFILES,
    AV_BENCHMARK_NOT_REQUESTED, AV_BENCHMARK_UNKNOWN_PROFILE,
    AV_BENCHMARK_STEPS_DENIED, AV_BENCHMARK_SEED_DENIED
} av_benchmark_status;

/* Call after AV_CLI_OK. First profile is the default; terminate with {0}.
 * On failure leave out unchanged. The profile list must outlive the result. */
av_benchmark_status av_benchmark_resolve(av_benchmark_result *out,
                                         const av_benchmark_profile profiles[],
                                         const av_benchmark_cli *request,
                                         const av_cli_args *args);

#endif
