# Development handover

The `config` module provides a [startup resolver](docs/config.md) with
injected reads and native tests. No companion libraries are required. The ADL
smoke link is a test harness, not a runtime choice for consumers.

Next: provide a separate MOS 3.0+ reader. Verify actual names, types,
lengths and termination before returning text. See [design commitments](docs/architecture.md)
and [build instructions](BUILD.md).
