# Development handover

Development builds may select `benchmark` for [profile resolution](docs/benchmark.md).
The consumer owns the profiles. Parse, resolve the request, then pass a
non-null config profile for reference runs. `bench06` exercises real MOS
arguments. Execution, timing and reporting are still open.

`cli` uses the independently selectable `decimal` module. See
[CLI integration](docs/cli.md) for per-game option lists, startup order and
extension handlers. The `cli05` ADL test uses the real MOS argument vector.

The `config` module provides a [startup resolver](docs/config.md) with
injected reads and native tests. No companion libraries are required. The ADL
smoke link is a test harness, not a runtime choice for consumers.

`mos_env` provides the optional MOS 3.0+ reader. Its private lookup bridge
is isolated for later runtime integration. See [design commitments](docs/architecture.md)
and [build instructions](BUILD.md) for the `env04.bin` target check.
