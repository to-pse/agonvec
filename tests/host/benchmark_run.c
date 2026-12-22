/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark_run.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static av_benchmark_result resolve(const char *name, uint32_t steps)
{
    static const av_benchmark_profile profiles[] = {
        {"quick", 1, 3600, 42, true, AV_BENCHMARK_STEPS},
        {"extra", 2, 0, 0, false, 0},
        {0}
    };
    const av_benchmark_cli request = {.requested = name != NULL, .name = name, .steps = steps};
    av_benchmark_result result;
    av_cli_args args = {0};
    CHECK(av_benchmark_resolve(&result, profiles, &request, &args) == AV_BENCHMARK_OK);
    return result;
}

static void check_stopped(av_benchmark_run *run, uint8_t status, uint32_t count)
{
    uint32_t budget = run->budget;
    CHECK(!av_benchmark_can_step(run) && run->status == status && run->completed == count);
    av_benchmark_step_done(run);
    av_benchmark_abort(run);
    av_benchmark_fail(run);
    av_benchmark_step_done(run);
    CHECK(!av_benchmark_can_step(run) && run->status == status && run->completed == count);
    CHECK(run->budget == budget);
}

static void initialization(void)
{
    av_benchmark_run run = {0};
    av_benchmark_result off = resolve(NULL, 0), extra = resolve("extra", 0);
    av_benchmark_result one = resolve("quick", 1);
    check_stopped(&run, AV_BENCHMARK_IDLE, 0);
    CHECK(!av_benchmark_run_init(&run, &off));
    CHECK(!av_benchmark_run_init(&run, &extra));
    CHECK(!av_benchmark_run_init(&run, NULL) && !av_benchmark_run_init(NULL, &one));
    CHECK(run.status == AV_BENCHMARK_IDLE && !run.budget);
    CHECK(av_benchmark_run_init(&run, &one));
    CHECK(run.status == AV_BENCHMARK_ACTIVE && av_benchmark_can_step(&run));
    CHECK(run.budget == 1 && !run.completed);
    av_benchmark_step_done(&run);
    CHECK(!av_benchmark_run_init(&run, &extra));
    check_stopped(&run, AV_BENCHMARK_COMPLETE, 1);
    CHECK(av_benchmark_run_init(&run, &one));
    av_benchmark_abort(&run);
    check_stopped(&run, AV_BENCHMARK_ABORTED, 0);
}

static void independent_runs(void)
{
    av_benchmark_result two = resolve("quick", 2);
    av_benchmark_result longer = resolve("quick", 0);
    av_benchmark_run a, b;
    CHECK(av_benchmark_run_init(&a, &two) && av_benchmark_run_init(&b, &longer));
    av_benchmark_step_done(&a);
    CHECK(av_benchmark_can_step(&a) && a.completed == 1 && b.completed == 0);
    av_benchmark_step_done(&b);
    av_benchmark_abort(&b);
    av_benchmark_step_done(&a);
    check_stopped(&a, AV_BENCHMARK_COMPLETE, 2);
    check_stopped(&b, AV_BENCHMARK_ABORTED, 1);
    CHECK(av_benchmark_run_init(&b, &longer));
    av_benchmark_step_done(&b);
    av_benchmark_step_done(&b);
    av_benchmark_fail(&b); /* Third update did not finish. */
    check_stopped(&b, AV_BENCHMARK_FAILED, 2);
    CHECK(av_benchmark_run_init(&b, &two));
    CHECK(b.budget == 2 && !b.completed && av_benchmark_can_step(&b));
}

static void frames(void)
{
    av_benchmark_result result = resolve("quick", 0);
    av_benchmark_run run;
    CHECK(av_benchmark_run_init(&run, &result));
    unsigned updates = 0, round_steps = 0, restarts = 0;
    for (unsigned frame = 0; frame < 2000 && av_benchmark_can_step(&run); ++frame) {
        unsigned due = frame % 2 ? 7 : 0;
        for (unsigned step = 0; step < due && av_benchmark_can_step(&run); ++step) {
            if (round_steps == 1000) {
                round_steps = 0;
                ++restarts;
            }
            ++round_steps;
            ++updates;
            av_benchmark_step_done(&run);
        }
        CHECK(run.completed == updates);
    }
    CHECK(updates == 3600 && restarts == 3 && round_steps == 600);
    check_stopped(&run, AV_BENCHMARK_COMPLETE, 3600);
}

static void boundaries(void)
{
    const uint32_t limits[] = {0x00ffffffUL, 0x01000000UL, 0x01000001UL,
                               0xfffffffeUL, UINT32_MAX};
    for (size_t i = 0; i < sizeof limits / sizeof limits[0]; ++i) {
        av_benchmark_result result = resolve("quick", limits[i]);
        av_benchmark_run run;
        CHECK(av_benchmark_run_init(&run, &result) && run.budget == limits[i]);
        run.completed = limits[i] - 2; /* Test-only near-limit setup. */
        av_benchmark_step_done(&run);
        CHECK(av_benchmark_can_step(&run) && run.completed == limits[i] - 1);
        av_benchmark_step_done(&run);
        check_stopped(&run, AV_BENCHMARK_COMPLETE, limits[i]);
    }
}

int main(void)
{
    initialization();
    independent_runs();
    frames();
    boundaries();
    puts("benchmark run: OK");
    return 0;
}
