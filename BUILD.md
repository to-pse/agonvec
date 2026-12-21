# Building and integrating

Use GNU Make and a C11 compiler (`HOST_CC`, default `cc`) for host tests.
The ADL build uses agondev 0.23 at `/opt/agondev-0.23`; override `ADL_PREFIX`
for a different installation directory. Clean before changing toolchains.

```sh
make host                        # build native smoke program
make test                        # run smoke and selected module tests
make adl                         # build the MOS program and link map
make -j2                         # both builds, release by default
make CONFIG=development test adl
make AGONVEC_MODULES="config mos_env" test adl  # include MOS reader and env04
make AGONVEC_MODULES= test adl   # smoke only, no library modules
sh tools/check-build.sh          # two clean builds of both profiles; compare binaries
make clean                       # remove both targets and profiles
```

The repository build selects `config` by default. Outputs are under
`build/{host,adl}/{release,development}/`. Other selections use subdirectories
`none/`, `mos_env/` or `config-mos_env/` to prevent stale links. Release defines
`NDEBUG`; development defines `AGONVEC_DEVELOPMENT=1`. Both use `-O2` on
the host and `-Oz` on ADL. The check script uses `grep` and `sha256sum` on
Linux and leaves the second build in place.

Only standalone ADL tests link the SDK runtime. Copy `smoke.bin` to a
test SD directory on MOS 3.0+ and enter `RUNBIN smoke.bin` to see the
version, target and profile. Building the file does not run it.

The host `mos_env` test replaces only the function lookup with a fixture.
For the combined ADL check copy `build/adl/release/config-mos_env/env04.bin`
to a test SD directory and see [the reader example](docs/config.md#mos-reader).
For an automated run on Linux, supply the Fab CLI and a MOS 3 image with
HostFS support. The script creates a temporary SD directory for the test.

```sh
python3 tests/adl/check_env.py build/adl/release/config-mos_env/env04.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
```

## Consumer makefile

```make
AGONVEC_MODULES := config
include third_party/agonvec/mk/agonvec.mk
CPPFLAGS += $(AGONVEC_CPPFLAGS)
SOURCES  += $(AGONVEC_SOURCES)
```

Set the space-separated module list before inclusion. `config` selects
`src/config.c`. For an ADL consumer, `mos_env` independently selects
`src/mos_env.c` and `src/mos_lookup.asm` (assemble with `-march=ez80+full`
and the SDK include directory). The fragment defaults to headers only.
Unknown names stop Make. The fragment adds no build rules, toolchain,
libraries or linker options. The application compiles the chosen sources
and owns the final link.
