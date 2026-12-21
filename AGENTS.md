# Working on agonvec

- Read [HANDOVER.md](HANDOVER.md) and [the design](docs/architecture.md)
  before changing module boundaries.
- Keep public documentation and code comments in English. Use
  `SPDX-License-Identifier: GPL-3.0-or-later` for original source files.
- Follow [the source rules](src/README.md). Never discover modules by
  scanning directories or pull game headers into the library.
- Keep host fixtures in `tests/host/`, target checks in `tests/adl/` and
  development or analysis utilities in `tools/`.
- Run relevant checks from [BUILD.md](BUILD.md). Distinguish cross-builds
  from executed target tests. Keep generated files under `build/`.
