# agonvec

Source-based C library for vector arcade games on Agon computers running MOS 3.0 or later.
[cli and decimal](docs/cli.md) parse selected startup options and bounded numeric fields.
[config](docs/config.md) resolves startup settings and descriptive metadata
from parsed options and an injected reader. The optional `mos_env` module
reads named MOS system variables.
Development builds can select [benchmark profiles](docs/benchmark.md)
to resolve run parameters before startup.
Both profiles can select [CSV export](docs/csv.md) to create a numbered
file from a static header and a bounded row emitter. Optional [wide fields,
report metadata and Development benchmark export](docs/benchmark-csv.md)
add schema-2 reporting after a run.

Run `make test` for native tests or `make adl` for the eZ80 build.
See [BUILD.md](BUILD.md) for requirements and integration,
[DESIGN.md](DESIGN.md) for architecture and [ROADMAP.md](ROADMAP.md)
for proposed work.

Copyright (C) 2026 agonvec contributors. Licensed under the GNU General Public
License, version 3 or (at your option) any later version
([GPL-3.0-or-later](LICENSE)). Distributed without warranty.
