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
make AGONVEC_MODULES= test adl   # smoke only, no library modules
sh tools/check-build.sh          # two clean builds of both profiles; compare binaries
make clean                       # remove both targets and profiles
```

The repository build selects `config` by default. Outputs are under
`build/{host,adl}/{release,development}/`, with `none/` for the empty
selection to prevent stale links when switching. Release defines
`NDEBUG`; development defines `AGONVEC_DEVELOPMENT=1`. Both use `-O2` on
the host and `-Oz` on ADL. The check script uses `grep` and `sha256sum` on
Linux and leaves the second build in place.

Only the standalone ADL test links the SDK runtime. Copy `smoke.bin` to a
test SD directory on MOS 3.0+ and enter `RUNBIN smoke.bin` to see the
version, target and profile. Building the file does not run it.

## Consumer makefile

```make
AGONVEC_MODULES := config
include third_party/agonvec/mk/agonvec.mk
CPPFLAGS += $(AGONVEC_CPPFLAGS)
SOURCES  += $(AGONVEC_SOURCES)
```

Set the space-separated module list before inclusion. `config` selects
`src/config.c`. The fragment defaults to an empty list (headers only).
Unknown names stop Make. The fragment adds no build rules, toolchain,
libraries or linker options. The application compiles the chosen sources
and owns the final link.
