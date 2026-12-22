/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark.h>
#include <agonvec/decimal.h>
#include <string.h>

static bool valid_name(const char *name)
{
    if (!*name) return false;
    for (; *name; ++name)
        if (*name < '!' || *name > '~' || *name == '=') return false;
    return true;
}

static av_cli_status select_profile(av_cli_args *args, void *ctx, const char *value)
{
    (void)args;
    av_benchmark_cli *request = ctx;
    if (!request) return AV_CLI_BAD_ARGUMENT;
    if (value && !valid_name(value)) return AV_CLI_INVALID;
    request->requested = true;
    request->name = value;
    return AV_CLI_OK;
}

static av_cli_status set_steps(av_cli_args *args, void *ctx, const char *value)
{
    (void)args;
    av_benchmark_cli *request = ctx;
    if (!request) return AV_CLI_BAD_ARGUMENT;
    return av_decimal_u32(value, strlen(value), 1, UINT32_MAX, &request->steps)
        ? AV_CLI_OK : AV_CLI_INVALID;
}

const av_cli_option av_cli_benchmark = {
    "benchmark", AV_CLI_OPTIONAL("NAME"), "Run default or named profile", select_profile
};
const av_cli_option av_cli_benchmark_steps = {
    "benchmark-steps", "N", "Simulation steps 1..4294967295", set_steps
};

av_benchmark_status av_benchmark_resolve(av_benchmark_result *out,
                                         const av_benchmark_profile profiles[],
                                         const av_benchmark_cli *request,
                                         const av_cli_args *args)
{
    if (!out || !profiles || !request || !args) return AV_BENCHMARK_BAD_ARGUMENT;
    if (!request->requested) {
        if (request->steps || request->name) return AV_BENCHMARK_NOT_REQUESTED;
        *out = (av_benchmark_result){0};
        return AV_BENCHMARK_OK;
    }

    if (!profiles->name) return AV_BENCHMARK_BAD_PROFILES;
    const av_benchmark_profile *selected = request->name ? NULL : profiles;
    for (const av_benchmark_profile *p = profiles; p->name; ++p) {
        if (!valid_name(p->name) || (p->overrides & ~(AV_BENCHMARK_STEPS | AV_BENCHMARK_SEED)))
            return AV_BENCHMARK_BAD_PROFILES;
        for (const av_benchmark_profile *q = profiles; q != p; ++q)
            if (q->id == p->id || !strcmp(q->name, p->name)) return AV_BENCHMARK_BAD_PROFILES;
        if (request->name && !strcmp(p->name, request->name)) selected = p;
    }
    if (!selected) return AV_BENCHMARK_UNKNOWN_PROFILE;
    if (request->steps && (!selected->steps || !(selected->overrides & AV_BENCHMARK_STEPS)))
        return AV_BENCHMARK_STEPS_DENIED;
    if (args->seed && (!selected->seed || !(selected->overrides & AV_BENCHMARK_SEED)))
        return AV_BENCHMARK_SEED_DENIED;

    out->profile = selected;
    out->steps = request->steps ? request->steps : selected->steps;
    out->seed = args->seed ? args->seed : selected->seed;
    out->modified = out->steps != selected->steps || out->seed != selected->seed;
    out->reference = selected->reference && !out->modified;
    return AV_BENCHMARK_OK;
}
