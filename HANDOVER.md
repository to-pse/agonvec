# Development handover

The current tree provides a version header, an empty module registry and
host and ADL smoke programs. No companion libraries are required. The ADL
smoke link is a test harness, not a runtime choice for consumers.

Next: design a host-testable settings resolver with injected reads and
already parsed arguments. Cover precedence, invalid input, provenance and
the distinction between reference settings and descriptive metadata.
Keep MOS access separate. See [design commitments](docs/architecture.md)
and [build instructions](BUILD.md).
