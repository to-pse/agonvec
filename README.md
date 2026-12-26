# agonvec 0.1.11

Source-based C modules for vector arcade games on Agon computers (eZ80
ADL, agondev 0.23, MOS 3.0+). The game owns its loop, state and buffers.
Select modules in [mk/agonvec.mk](mk/agonvec.mk) and compile the resolved
sources with your game. Start with the [consumer makefile](BUILD.md#consumer-makefile)
and [public headers](include/agonvec/).

Read the [Architecture & Developer Guide](docs/developer-guide.md) for a first ADL application and a walkthrough of all three reference projects.

**New in 0.1.11:** [score recovery](docs/scorestore.md#detecting-io-errors-during-recovery)
can report a read error even when a later copy loads. Existing callers
can keep using `av_scorestore_load`. See the [changelog](ROADMAP.md#development-version-history).

## Module guide

| Task | Selections |
|---|---|
| Startup | [cli, decimal](docs/cli.md), [config, mos_env](docs/config.md) |
| Simulation and controls | [clock, stats](docs/clock.md), [input, input_auto, input_cli](docs/input.md), [rng, rng16](docs/rng.md) |
| Drawing and transport | [display](docs/display.md), [plot](docs/plot.md), [vdp](docs/vdp.md), [resident, resident_group](docs/resident.md) |
| Vector lettering | [font](docs/font.md), [text, text_relative](docs/text.md), [text_fields, text_resident](docs/text-fields.md) |
| Highscores | [scores](docs/scores.md), [scorecodec](docs/scorecodec.md), [scorestore](docs/scorestore.md), [scoreedit, scoreedit_view](docs/scoreedit.md), [scores_view](docs/text-fields.md) |
| Sound | [audio, audio_external, audio_diagnostics](docs/audio.md) |
| Reporting | [csv](docs/csv.md), [csv_wide, report_platform, report_meta, benchmark_csv](docs/benchmark-csv.md), [benchmark](docs/benchmark.md) |

`benchmark`, `benchmark_csv` and `audio_diagnostics` require
`CONFIG=development`. Run `make AGONVEC_MODULES=scorestore test-scorestore`
for a native test with simulated I/O. `make adl` cross-builds the default
selection; see [BUILD.md](BUILD.md) for other selections and target execution.
See [DESIGN.md](DESIGN.md) for ownership and [ROADMAP.md](ROADMAP.md)
for dependencies, measured costs and proposed work.

## License and origins

Copyright (C) 2026 agonvec contributors. Licensed under the GNU General Public
License, version 3 or (at your option) any later version
([GPL-3.0-or-later](LICENSE)). Distributed without warranty.
Adaptations from AGONOIDS and AGONZONE include vector glyphs, drawing,
input, sound and score handling. Retain the source-specific credits and
notices, including Copyright (C) 2026 Tobias Erichsen.
