# Development handover

The 0.1.0 development tree provides startup configuration, CLI parsing,
Development-only benchmark control, direct PLOT output, display geometry
and vector font data with logical metrics.
Game integration is pending.
Read [DESIGN.md](DESIGN.md) for constraints and [ROADMAP.md](ROADMAP.md)
for the proposed sequence. Next: glyph and caption emission.

The optional [font](docs/font.md) supplies 48 constant paths and reusable
metrics for heights 6…72. `font11` checks representative events and metrics
via RUNBIN; host tests compare every path. Preserve the consumer's choice
of missing glyph, size fallback and odd-width centering. Use one cursor per
traversal. Check large dots and final pen position when adding drawing.
The SDK supplies `__bdivu` for size setup; verify availability before linking
with a reduced runtime.

Initialize [display](docs/display.md) once per layout. Keep raster anchors
fixed and round each logical X offset from the same origin. `display10`
checks both aspects and, when `plot` is selected, the resulting command bytes.

The optional [PLOT writer](docs/plot.md) builds complete command groups
in caller storage. `plot09` checks bytes and state via RUNBIN. Keep its
relative overflow cases when changing coordinate types: native ADL `int`
sums passed where a 16-bit variant failed in the ADL emulator.

Development builds may select `benchmark` for [profiles and fixed-step runs](docs/benchmark.md).
The consumer owns the profiles. Parse, resolve the request, then pass a
non-null config profile for reference runs. For step-based profiles, include
`benchmark_run.h`, check before each update and count only completed updates.
Keep the controller across game restarts. `bench06` checks profile selection;
`bench07` checks transitions and counter boundaries via MOS. The consumer
owns the loop. Timing and reporting are still open.

`cli` uses the independently selectable `decimal` module. See
[CLI integration](docs/cli.md) for per-game option lists, startup order and
extension handlers. The `cli05` ADL test uses the real MOS argument vector.

The `config` module provides a [startup resolver](docs/config.md) with
injected reads and native tests. No companion libraries are required. The ADL
smoke link is a test harness, not a runtime choice for consumers.

`mos_env` provides the optional MOS 3.0+ reader. Its private lookup bridge
is isolated for later runtime integration. See [design commitments](docs/architecture.md)
and [build instructions](BUILD.md) for the `env04.bin` target check.
