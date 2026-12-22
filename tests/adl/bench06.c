/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark.h>
#include <agon/mos.h>

static const av_benchmark_profile profiles[] = {
    {"quick", 7, 3600, 42, true, AV_BENCHMARK_STEPS | AV_BENCHMARK_SEED},
    {"full", 2, 16777216UL, 123, true, 0},
    {"extra", 8, 0, 0, false, 0},
    {0}
};
static const av_cli_option *const options[] = {
    &av_cli_benchmark, &av_cli_benchmark_steps, &av_cli_seed, NULL
};

static void number(uint32_t n)
{
    char digits[11];
    char *p = digits + sizeof digits;
    *--p = 0;
    do {
        *--p = '0' + n % 10;
        n /= 10;
    } while (n);
    mos_putstring(p);
}

int main(int argc, char **argv)
{
    av_cli_args args;
    av_benchmark_cli request = {0};
    av_benchmark_result r;
    mos_putstring("bench06: ");
    if (av_cli_parse(&args, argc, argv, options, &request) != AV_CLI_OK) {
        mos_putstring("parse error");
    } else {
        av_benchmark_status status = av_benchmark_resolve(&r, profiles, &request, &args);
        if (status == AV_BENCHMARK_STEPS_DENIED) mos_putstring("steps denied");
        else if (status != AV_BENCHMARK_OK) mos_putstring("resolve error");
        else if (!r.profile) mos_putstring("off");
        else {
            mos_putstring(r.profile->name);
            mos_putstring(r.reference ? " ref " : r.modified ? " modified " : " other ");
            number(r.steps);
            mos_putstring(" ");
            number(r.seed);
        }
    }
    mos_putstring("\r\n");
    return 0;
}
