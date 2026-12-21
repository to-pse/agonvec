# Development handover

The `config` module provides a [startup resolver](docs/config.md) with
injected reads and native tests. No companion libraries are required. The ADL
smoke link is a test harness, not a runtime choice for consumers.

`mos_env` provides the optional MOS 3.0+ reader. Its private lookup bridge
is isolated for later runtime integration. See [design commitments](docs/architecture.md)
and [build instructions](BUILD.md) for the `env04.bin` target check.
