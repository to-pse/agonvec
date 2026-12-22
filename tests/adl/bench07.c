/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark_run.h>
#include <agon/mos.h>

_Static_assert(sizeof(av_benchmark_run) == 9, "Unexpected ADL run layout");

static const av_benchmark_profile profiles[] = {
    {"quick", 1, 2, 0, true, AV_BENCHMARK_STEPS}, {0}
};
static const av_cli_option *const options[] = {
    &av_cli_benchmark, &av_cli_benchmark_steps, NULL
};

/* Keep the target transitions observable: otherwise -Oz folds the entire
 * near-limit sequence back to the input budget, even for runtime arguments. */
static __attribute__((noinline)) bool start(av_benchmark_run *run, const av_benchmark_result *result)
{
    return av_benchmark_run_init(run, result);
}

static __attribute__((noinline)) void step(av_benchmark_run *run)
{
    av_benchmark_step_done(run);
}

static __attribute__((noinline)) void cancel(av_benchmark_run *run)
{
    av_benchmark_abort(run);
}

static __attribute__((noinline)) void fail(av_benchmark_run *run)
{
    av_benchmark_fail(run);
}

static bool check_run(av_benchmark_run *run, const av_benchmark_result *result)
{
    if (av_benchmark_can_step(run) || !start(run, result)) return false;
    if (!av_benchmark_can_step(run) || run->completed || run->budget != result->steps)
        return false;
    cancel(run);
    step(run);
    fail(run);
    if (run->status != AV_BENCHMARK_ABORTED || run->completed) return false;

    if (result->steps > 1) {
        if (!start(run, result)) return false;
        step(run);
        fail(run);
        cancel(run);
        step(run);
        if (run->status != AV_BENCHMARK_FAILED || run->completed != 1) return false;
    }

    if (!start(run, result) || run->completed) return false;
    if (result->steps > 1) {
        run->completed = result->steps - 2; /* Test-only near-limit setup. */
        step(run);
        if (run->completed != result->steps - 1 || !av_benchmark_can_step(run)) return false;
    }
    step(run);
    if (av_benchmark_can_step(run) || run->completed != result->steps) return false;
    step(run);
    cancel(run);
    fail(run);
    return run->status == AV_BENCHMARK_COMPLETE && run->completed == result->steps &&
           run->budget == result->steps;
}

int main(int argc, char **argv)
{
    av_cli_args args;
    av_benchmark_cli request = {0};
    av_benchmark_result result;
    av_benchmark_run run = {0};
    if (av_cli_parse(&args, argc, argv, options, &request) != AV_CLI_OK ||
        av_benchmark_resolve(&result, profiles, &request, &args) != AV_BENCHMARK_OK ||
        !check_run(&run, &result)) {
        mos_putstring("bench07: FAIL\r\n");
        return 1;
    }
    char hex[9] = {0};
    uint32_t count = run.completed;
    for (int i = 7; i >= 0; --i) {
        hex[i] = "0123456789ABCDEF"[count & 15];
        count >>= 4;
    }
    mos_putstring("bench07: ");
    mos_putstring(hex);
    mos_putstring("\r\n");
    return 0;
}
