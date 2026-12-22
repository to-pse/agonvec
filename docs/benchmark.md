# Benchmark profiles and step budgets

Select `benchmark` with `CONFIG=development` and include
`<agonvec/benchmark.h>` only when `AGONVEC_BENCHMARK` is defined.
The module resolves a request. The game supplies its profiles and decides
how to run them.

| Argument | Meaning |
|---|---|
| `--benchmark` | Select the first profile in the table. |
| `--benchmark=NAME` | Select a profile by exact, case-sensitive name. |
| `--benchmark-steps=N` | Override the simulation budget, 1..4294967295 steps. Requires a benchmark. |
| `--seed=N` | Use the common seed option, 1..65535. Also valid in normal play. |

Use the [CLI conventions](cli.md). An empty `--benchmark=` is invalid.
The last syntactically valid occurrence of each option wins; a syntax error
stops parsing. The resolver checks the final name and overrides together,
regardless of argument order. A numeric name never sets the step budget.

## Consumer example

```c
static const av_benchmark_profile profiles[] = {
    /* name, id, steps, seed, reference, allowed overrides */
    {"quick", 7, 3600, 42, true, AV_BENCHMARK_STEPS | AV_BENCHMARK_SEED},
    {"full",  2, 7200, 42, true, 0},
    {"extra", 8, 0,     0, false, 0},
    {0}
};
static const av_cli_option *const options[] = {
    &av_cli_help, &av_cli_seed, &av_cli_benchmark, &av_cli_benchmark_steps, NULL
};
```

`quick` and `full` are conventional names. No names, IDs, budgets or seeds
are built in. Terminate the table with `{0}`. Use unique `uint16_t` IDs
and unique nonempty names (visible ASCII except `=`). Each zero `steps`
or `seed` means the parameter does not apply and cannot be overridden.
Otherwise the profile supplies its initial value. An explicit setting needs
the corresponding permission bit, even if it matches the profile.

```c
av_cli_args args;
av_benchmark_cli request = {0};
av_benchmark_result run;
av_cli_status status = av_cli_parse(&args, argc, argv, options, &request);
if (status == AV_CLI_OK) {
    av_benchmark_status result =
        av_benchmark_resolve(&run, profiles, &request, &args);
    if (result == AV_BENCHMARK_OK) {
        /* Select config for this separate startup step. */
        static const av_config_profile isolated = {0};
        const av_config_profile *policy = run.reference ? &isolated : NULL;
        config_status = av_config_resolve(&snapshot, &args.config, policy, reader, env);
    }
}
```

Initialize the request before each parse. It can also be the first member
of a larger game context. Keep `argv` valid until resolution and the table
valid while using `run.profile`. Handle help, version and errors before
reading settings. Check the [config](config.md) result before starting.

On success, `run.profile == NULL` means normal play; use `args.seed` as
usual. Otherwise use `run.steps` and `run.seed`. `run.modified` indicates
an actual change. `run.reference` requires a reference profile and no
change. Repeating an allowed reference value preserves reference status.
On failure the resolver leaves `run` unchanged. The status distinguishes
bad arguments or profiles, steps without a benchmark, unknown profiles and
denied steps or seed.

Reference runs require a non-null config profile to skip environment
settings. Lock aspect there if required. Platform metadata remains available
for reports and must not affect simulation or hashes. The game still owns
audio, diagnostics, score eligibility and autopilot policy.

## Fixed-step runs

Include `<agonvec/benchmark_run.h>` in a development consumer that needs
step counting. The controller consists of `static inline` functions; a
profile-only consumer needs no additional object. Keep one `av_benchmark_run`
per independent run. Read `status`, `completed` and `budget` directly. Only
the controller should write these fields.

| Operation | Effect |
|---|---|
| `av_benchmark_run state = {0};` | `AV_BENCHMARK_IDLE`, no step allowed. |
| `av_benchmark_run_init(&state, &run)` | Start or restart from a resolved profile. Copy the effective budget, clear the count and enter `AV_BENCHMARK_ACTIVE`. Return `false` without changing the state for a null argument, normal play or a profile without a budget. |
| `av_benchmark_can_step(&state)` | True only while active. Check before **each** update. |
| `av_benchmark_step_done(&state)` | Count one completed update. Step N enters `AV_BENCHMARK_COMPLETE` immediately. |
| `av_benchmark_abort(&state)` | Enter `AV_BENCHMARK_ABORTED` on user cancellation. |
| `av_benchmark_fail(&state)` | Enter `AV_BENCHMARK_FAILED` on error. |

Only active runs accept steps, cancellation or failure. The first terminal
state and its count persist until a successful explicit initialization.
Both counters are `uint32_t`. The final increment reaches the budget,
including `UINT32_MAX`; no extra increment is needed to detect completion.

The game decides when an update is complete. A frame may have zero or many
updates. Drawing, display lists, VDP traffic, synchronization, menus and
waiting do not consume steps. Restarting a round resets game state only.
Process cancellation and errors between updates; never count a partial one.

```c
/* run is the av_benchmark_result from successful startup above. */
av_benchmark_run state = {0};
if (av_benchmark_run_init(&state, &run)) {
    while (av_benchmark_can_step(&state)) {
        unsigned due = updates_this_frame();  /* may be zero */
        for (unsigned i = 0; i < due && av_benchmark_can_step(&state); ++i) {
            if (user_cancelled()) {
                av_benchmark_abort(&state);
                break;
            }
            if (round_over()) restart_round();
            if (!finish_one_update()) {
                av_benchmark_fail(&state);
                break;
            }
            av_benchmark_step_done(&state);
        }
        draw_frame();
    }
    /* Inspect state.status and state.completed. */
}
```
