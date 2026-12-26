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
make AGONVEC_MODULES=plot test adl              # direct PLOT lists and plot09.bin
make AGONVEC_MODULES=display test adl           # geometry and display10.bin
make AGONVEC_MODULES="display plot" test adl    # also compare corrected PLOT bytes
make AGONVEC_MODULES=font test adl              # glyphs, metrics and font11.bin
make AGONVEC_MODULES="font display plot" test adl  # also check cell positioning on host
make AGONVEC_MODULES=text test adl              # direct vector text and text12.bin
make AGONVEC_MODULES=text_relative test-text adl # also check relative programs and cell MOVEs
make AGONVEC_MODULES=scores test adl            # in-memory ranking and scores13.bin
make AGONVEC_MODULES=scorecodec test adl        # file formats and codec14.bin
make AGONVEC_MODULES=scorestore test            # codec inspection and injected host I/O
make -f tests/adl/store.mk                     # isolated store15.bin, AGONRUNTIME-ADDON 0.1.5
make AGONVEC_MODULES=csv test adl               # injected host I/O, csv25 and csvfull (see below)
make AGONVEC_MODULES=clock test adl             # fixed simulation steps
make AGONVEC_MODULES=stats test adl             # independent frame and step rates
make AGONVEC_MODULES="clock stats" test adl     # both timing checks in clock16.bin
make AGONVEC_MODULES=input test adl             # physical masks, edges and repeat
make AGONVEC_MODULES="input_auto input_cli" test adl  # also selection and CLI
make inputtest                                 # interactive MOS input diagnostics
make AGONVEC_MODULES=scoreedit test-scoreedit adl       # editor logic and edit18.bin
make AGONVEC_MODULES=scoreedit_view test-scoreedit adl  # include both vector layouts
make AGONVEC_MODULES=vdp test adl               # ordered transport and vdp19.bin
make AGONVEC_MODULES=resident test-resident adl # resident packets and res20.bin
make AGONVEC_MODULES=resident_group test-resident-group adl # external fences and res28.bin
make residenttest                              # manual graphical comparison
make AGONVEC_MODULES=scores_view test-text21 adl # direct fields and score page
make AGONVEC_MODULES="text_resident scores_view" test-text21 adl
make texttest                                  # manual text and score comparison
make AGONVEC_MODULES=audio test-audio adl       # audio packets and audio22.bin
make AGONVEC_MODULES=audio_external test-audio-external adl  # audio30.bin
make CONFIG=development AGONVEC_MODULES=audio_diagnostics test-audio-external adl
make audiotest                                 # manual sound check
make AGONVEC_MODULES=rng test adl               # RNG vectors, period and rng23.bin
make AGONVEC_MODULES=rng16 test adl             # all Xorshift16 inputs and rng23.bin
make AGONVEC_MODULES="rng rng16" test adl       # both generators in rng23.bin
make AGONVEC_MODULES=decimal test adl           # bounded decimal fields only
make AGONVEC_MODULES="cli config" test adl      # native resolver integration
make AGONVEC_MODULES="cli config mos_env" test adl  # also build cli05.bin
make AGONVEC_MODULES="config mos_env" test adl  # include MOS reader and env04
make CONFIG=development AGONVEC_MODULES=benchmark test adl  # bench06.bin and bench07.bin
make CONFIG=development AGONVEC_MODULES="benchmark config" test adl
make AGONVEC_MODULES= test adl   # smoke only, no library modules
sh tools/check-build.sh          # two clean builds of both profiles; compare binaries
make clean                       # remove both targets and profiles
```

The repository build selects `config` by default. Outputs are under
`build/{host,adl}/{release,development}/`. Other selections use `none/` or
the sorted, hyphen-separated resolved module names to prevent stale links. Release defines
`NDEBUG`; development defines `AGONVEC_DEVELOPMENT=1`. Both use `-O2` on
the host and `-Oz` on ADL. The check script uses `grep` and `sha256sum` on
Linux and leaves the second build in place.

The top-level ADL tests link the SDK runtime. The isolated `store.mk`
and `csv.mk` fixtures use the addon instead. Copy `smoke.bin` to a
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
python3 -B tests/adl/check_cli.py build/adl/release/cli-config-decimal-mos_env/cli05.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_benchmark.py build/adl/development/benchmark-cli-decimal/bench06.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_benchmark.py build/adl/development/benchmark-cli-decimal/bench07.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_plot.py build/adl/release/plot/plot09.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_display.py build/adl/release/display/display10.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_display.py build/adl/release/display-plot/display10.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_font.py build/adl/release/font/font11.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_text.py build/adl/release/display-font-plot-text/text12.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_text.py build/adl/release/display-font-plot-text-text_relative/text12.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_scores.py build/adl/release/scores/scores13.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_scorecodec.py build/adl/release/decimal-scorecodec-scores/codec14.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_scorestore.py build/adl/store-links/store15.bin --image \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_clock.py build/adl/release/clock-stats/clock16.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_input.py build/adl/release/cli-decimal-input-input_auto-input_cli/input17.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_scoreedit.py build/adl/release/display-font-plot-scoreedit-scoreedit_view-scores-text/edit18.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_vdp.py build/adl/release/vdp/vdp19.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_audio.py build/adl/release/audio-vdp/audio22.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_audio.py build/adl/release/audio_external-vdp/audio30.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_audio.py build/adl/development/audio_diagnostics-audio_external-vdp/audio30.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_rng.py build/adl/release/rng/rng23.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_rng.py build/adl/release/rng16/rng23.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_resident.py build/adl/release/plot-resident-vdp/res20.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_resident.py build/adl/release/resident_group-vdp/res28.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
python3 -B tests/adl/check_resident.py \
    build/adl/release/display-font-plot-resident-scores-scores_view-text-text_fields-text_resident-vdp/text21.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
```

`bench06` checks profile resolution. `bench07` checks run transitions and
the final increments near 24- and 32-bit limits using prepared counters.
`plot09` checks command bytes, capacity failures and pen tracking in memory.
`display10` checks local offsets and anchors on both profiles. With `plot`
selected it also checks the exact command bytes for a square in each aspect.
`font11` checks decoded paths, sizes, line extents and anchored cell positions.
`text12` compares in-memory PLOT bytes and pen state, including rollback.
With `text_relative` it also checks a zero MOVE, dot deltas and a 342-byte
title. The corresponding host test checks the original 45 paths at seven
heights and both aspects.
`scores13` checks top-ten order, ties, 32-bit boundaries and storage guards.
`codec14` imports both legacy formats and checks exact version 1 bytes,
round trips and rejection paths in memory.
Build `store15` with `tests/adl/store.mk` for an isolated link against
AGONRUNTIME-ADDON 0.1.5 (default `ADDON=../agonruntime-addon`). The original
0.1.4 reference is also accepted. Use a fresh `OBJDIR` when switching
add-on trees and pass its `store15.bin` to the checker. Run it only
through its checker. `--image` uses a disposable 32 MiB FAT16 image and
requires `mkfs.fat`, `fsck.fat` and `mcopy`; omit it for a temporary HostFS
directory. The host checks all score files after MOS loads and rotates
LF, CRLF and mixed legacy files, including a read-only 183-byte input.
`store15` also checks that a missing parent directory and a missing file
both allow backup recovery but only the former sets the load I/O flag.
`clock16` checks the live MOS counter and synthetic cases for the selected
timing modules. The host timing tests use synthetic samples only.
`input17` checks the MOS bitmap and GPIO reads against SDK accessors, then
uses synthetic masks. The checker supplies the arguments for `input_cli`.
`edit18` uses synthetic input and ticks. With `scoreedit_view` it also
checks the generated PLOT list in memory for both aspects.
`vdp19` captures split mode blocks with a test-only MOS wrapper and checks
synthetic U32 deadlines. It forwards live binary writes and ordinary and
measured GP requests to Fab CLI's Fake VDP. The final point query is
expected to time out because the emulator lacks point replies.
It does not verify graphics, physical swap timing or hardware throughput.
`res20` wraps writes and cursor queries in the test binary only. It models
VDP buffers locally and sends GP to Fab CLI. It exercises checked claims,
exclusive replacement and reverse prefix cleanup. The host `test-resident`
also injects GP timeouts, mismatches and a failure between header and data.
`res28` wraps MOS writes and uses local sysvars, echo and U32 time. It
checks packet boundaries, cross-range references, a late page, a 20000-byte
replay, measured completion, pending rejection and emergency cleanup.
For the [visual comparison](docs/resident.md#visual-check)
use `make residenttest` and `RUNBIN residenttest.bin` on graphical Fab or
hardware. The unwrapped binary is `build/adl/release/residenttest.bin`
(`development` with `CONFIG=development`).

`text21` checks numeric fields and, when selected, score pages and
expanded glyph programs. It compares all 47 checked and exclusive uploads
and text packets at heights 12, 20, 32 and 48. Resident selections use the same test-only
wrapping strategy as `res20`. `make texttest` builds the separate
[visual check](docs/text-fields.md#visual-check) at
`build/adl/release/texttest.bin`. Use `RUNBIN texttest.bin` in graphical Fab.

`audio30` wraps MOS writes and the U32 clock with isolated sysvars and
scripted replies. The Development selection also checks cursor, busy and
raw status queries. `audio22` captures MOS output, supplies audio replies and forwards GP
requests to Fab CLI. For the [listening test](docs/audio.md#interactive-check)
use `make audiotest` and `RUNBIN audiotest.bin` in graphical Fab.
The unwrapped binary is `build/adl/release/audiotest.bin` (`development`
with `CONFIG=development`).

The separate [interactive input test](docs/input.md#interactive-test) builds
`build/adl/release/inputtest.bin` with `make inputtest`. Copy it to the
Agon SD card and run `RUNBIN inputtest.bin`. It is not part of `make adl`.

## CSV checks

The [CSV module](docs/csv.md) uses AGONRUNTIME-ADDON on ADL. The isolated
CSV checks accept 0.1.2 and 0.1.5.
Set `ADDON=/path/to/agonruntime-addon` if it is not at `../agonruntime-addon`.
The native test uses its own four-operation fake. The standalone SDK links
add the addon's `rt_ffs_write` bridge. For an isolated comparison with
only the addon's headers, startup and archive, run from the project root:

```sh
make -f tests/adl/csv.mk AGONVEC_MODULES=
make -f tests/adl/csv.mk AGONVEC_MODULES=csv
make -f tests/adl/csv.mk CONFIG=development AGONVEC_MODULES=
make -f tests/adl/csv.mk CONFIG=development AGONVEC_MODULES=csv
```

Compare `csv25.bin` and `csv25.map` in `build/adl/csv-links/<profile>/{none,csv}`.
The separate `csvfull.bin` exercises partial and complete multi-row reports.
For execution, install `dosfstools` and `mtools` and use Fab CLI with image
support. This creates a fresh 32 MiB FAT16 image, boots twice and checks the
files after each boot. Evidence stays next to the first binary under `fat-*/`.

```sh
python3 -B tests/adl/check_csv.py build/adl/csv-links/release/csv/csv25.bin \
    build/adl/csv-links/development/csv/csvfull.bin \
    /path/to/agon-cli-emulator --mos /path/to/MOS.bin
```

## Benchmark CSV checks

Use Python 3.9+ and Git for the host checks. The provenance test makes
temporary local clones under `build/` and needs a checkout with history.
Wide arithmetic uses the same Python-generated integer oracle on both CPUs.

```sh
make AGONVEC_MODULES=csv_wide test adl
make AGONVEC_MODULES=report_platform test adl
make AGONVEC_MODULES=report_meta test adl
make CONFIG=development AGONVEC_MODULES=benchmark_csv test adl
make test-report-build
```

`benchmark_csv` is rejected unless `CONFIG=development`. To exercise
the addon-only links, the two arithmetic settings and the synthetic
consumers with [generated provenance](docs/benchmark-csv.md#build-provenance):

```sh
make -f tests/adl/csv.mk CONFIG=development AGONVEC_MODULES=csv_wide
make -f tests/adl/csv.mk CONFIG=development AGONVEC_MODULES=csv_wide OPT=-O2
make -f tests/adl/csv.mk CONFIG=development AGONVEC_MODULES=benchmark_csv all probes
make -f tests/adl/csv.mk CONFIG=development AGONVEC_MODULES="benchmark_csv config mos_env"
python3 -B tests/adl/check_bcsv.py /path/to/agon-cli-emulator --mos /path/to/MOS.bin
```

The same FAT16 prerequisites as above apply. `probes` creates separate
test-only stack watermark binaries. The last build uses the installed
agondev 0.23 release and generates `ao/` and `az/` metadata under its
selection directory. The emulator script checks both arithmetic runs,
real MOS environment reads and complete file bytes on the host. See
`fat-*/boot.log` there for the probe output.

## Developer guide PDF

Edit [the Markdown guide](docs/developer-guide.md) and its local illustrations.
From the repository root, run:

```sh
python3 tools/build-guide.py
```

Use Python 3, `markdown-it-py`, Chromium, Poppler's `pdftotext` and the
Liberation Sans, Liberation Mono and DejaVu Sans fonts. The reference
build uses markdown-it-py 3.0.0 and Chromium 156 on Linux. No network
access or ADL SDK is needed. The release artifact is
`build/developer-guide.pdf`; the intermediate HTML is also under `build/`.
Keep generated files out of source archives.

The `<!-- page -->` markers delimit A4 sheets. The script generates the
contents from level-two headings and uses [print styles](tools/guide.css).
Use the same renderer and fonts for matching pagination. Inspect the PDF
after edits, especially code, tables, figure labels and footer clearance.

## Consumer makefile

Use agondev 0.23. AGONOIDS and AGONZONE build from separate source
directories beside the game. The paths below are relative to the game
root; set the variables to absolute paths for another layout.

| Default path | Override | Version source | Build input |
|---|---|---|---|
| `../agonvec` | `AGONVEC_DIR` | `AGONVEC_VERSION` in [version.h](include/agonvec/version.h), 0.1.11 | [module manifest](mk/agonvec.mk), headers and selected sources |
| `../agonruntime-addon` | `AGONRUNTIME_ADDON_DIR` | `AGONRUNTIME_ADDON_VERSION` in `runtime.mk`, 0.1.5 | Both games build a private runtime per profile |
| `../ez80math` | `EZ80MATH_DIR` | `EZ80MATH_VERSION` in `public/ez80math.h`, 0.1.10 | Optimized AGONZONE only: `make lib`, then link `lib/libez80math.a` |

Each game Makefile checks the versions accepted by that game revision.
Older revisions may require an earlier agonvec. Pin each dependency to
a full Git commit ID in the consumer's build record. Compare `git rev-parse HEAD`
in each clean checkout with that record; a matching version alone cannot
identify the sources. The library does not fetch dependencies.

For distribution, export the game and each required library separately
from their recorded commits. For example, with `AGONVEC_COMMIT` set to
the recorded ID:

```sh
git -C ../agonvec archive --format=tar --prefix=agonvec/ "$AGONVEC_COMMIT" > agonvec.tar
```

Unpack the complete trees as siblings. Keep the IDs and
archive hashes with the build instructions, including the toolchain and
profile. Retain build scripts, license texts and notices. A source archive
has no local Git history; see [build provenance](docs/benchmark-csv.md#build-provenance)
for the difference between recorded origin and observed Git state.

```make
AGONVEC_DIR ?= ../agonvec
AGONVEC_MODULES := config
include $(AGONVEC_DIR)/mk/agonvec.mk
CPPFLAGS += $(AGONVEC_CPPFLAGS)
SOURCES  += $(AGONVEC_SOURCES)
```

Apply the flags to every affected translation unit. Use separate object
directories for different profiles and selections. Track transitive public
headers and private headers in rebuild rules and in Development input
lists, including `src/resident_internal.h` for resident I/O and
`src/audio_internal.h` for audio. Rebuild when changing pins.

Set the space-separated module list before inclusion. `cli` adds `decimal`
once for seed parsing. `AGONVEC_SELECTED` shows the resolved list. Select
`config` explicitly to call the resolver; CLI alone uses only its types.
`decimal` alone has no module dependencies. `config` selects
`src/config.c`. For an ADL consumer, `mos_env` independently selects
`src/mos_env.c` and `src/mos_lookup.asm` (assemble with `-march=ez80+full`
and the selected runtime's include directory for `agon/mos.inc`).
The fragment defaults to headers only.
Unknown names stop Make. The fragment adds no build rules, toolchain,
libraries or linker options. The application compiles the chosen sources
and owns the final link.

The independent [PLOT writer](docs/plot.md) selects only `src/plot.c` in
either profile. It requires no device or transport services.

For [game randomness](docs/rng.md), `rng` selects `src/rng_adl.asm`
and `rng16` (since 0.1.10) selects `src/rng16_adl.asm`. Assemble with `-march=ez80+full`.
The host build substitutes `src/rng.c` and `src/rng16.c`, respectively.

The [display geometry module](docs/display.md) selects `src/display.c`
in either profile. Its inline operations use native integers. It uses
`av_aspect` from `config.h` without selecting `config` or `plot`.

The [vector font](docs/font.md) selects only `src/font.c` in either profile.
It uses the anchor types and inline arithmetic from `display.h`. Select
`display` as well to initialize a display profile for raster positioning.

The [direct text module](docs/text.md) selects `src/text.c` and adds
`display`, `font` and `plot` once in either profile. It does not submit
the generated list or require a device runtime.

[`text_relative`](docs/text.md#bank-free-relative-programs) (since 0.1.7) adds `text`
and `src/text_relative.c`, without `resident`, `text_resident` or `vdp`.
Use `AGONVEC_CPPFLAGS` for all sources: `AGONVEC_TEXT_RELATIVE` or
`AGONVEC_TEXT_RESIDENT` enables one shared encoder in `src/text.c`.
The absolute-only selection omits the encoder and the relative writers.

[Text fields](docs/text-fields.md) add `text`; `scores_view` adds
`text_fields` and `scores`. Select `text_resident` to combine `text_fields`
and `resident`. Apply `AGONVEC_CPPFLAGS` to all sources since this selection
includes the bank in `av_text_field`.

The [highscore table](docs/scores.md) selects only `src/scores.c` in
either profile. The caller supplies the entry array.

The [highscore codec](docs/scorecodec.md) selects `src/scorecodec.c` and
adds `scores` and `decimal` once in either profile.

The [MOS score store](docs/scorestore.md) adds `scorecodec` and enables
its private inspection path with `AGONVEC_SCORESTORE`. Apply the manifest's
`AGONVEC_CPPFLAGS` to all sources. Use MOS 3 FatFS services on the target.
The host test links the same store source against test-only replacements.

The [initials editor](docs/scoreedit.md) adds `scores`. Its input and tick
helpers are inline. `scoreedit_view` adds `scoreedit` and `text`, including
`display`, `font` and `plot`. Neither selection adds MOS or file access.

The [VDP transport](docs/vdp.md) selects only `src/vdp.c`, including
[split mode transitions](docs/vdp.md#externally-synchronized-mode-transitions)
since 0.1.7. It needs
`mos_puts`, `mos_sysvars` and the startup `sys_vars` pointer on ADL.
With agondev 0.23 the object also references `__lsub` and `__lcmpu`
for measured deadlines, even when only the ordinary API is used.
The host fixture substitutes MOS and links `plot` to exercise early flush.

[Resident banks](docs/resident.md) add `plot` and `vdp`. `resident_group` (since 0.1.6)
selects only `vdp` as a dependency. Either selection includes
`src/resident_io.c` once and enables the private bounded cursor query.
Apply `AGONVEC_CPPFLAGS` to all sources. With agondev 0.23 check `__iand`
and `__ixor` in reduced runtimes for the group selection.

[Audio](docs/audio.md) adds `vdp` and enables its bounded setup reply
path with `AGONVEC_AUDIO`. Use the manifest flags for both sources.
Since 0.1.8, select `audio_external` for
[external scheduling](docs/audio.md#external-synchronization). It adds
`vdp` and builds `src/audio_external.c` without the automatic reply path.
`audio_diagnostics` (also since 0.1.8) selects this module and enables
`AGONVEC_AUDIO_DIAGNOSTICS` in Development only. Both owners
use `src/audio_internal.h`; include it in manual dependencies and build
provenance. Use `AGONVEC_CPPFLAGS` throughout.

For [timing](docs/clock.md), `clock` and `stats` each select just their own
C file. The interval helpers and ADL MOS sampler are header-only and can
be used without either module.

For [input](docs/input.md), assemble `src/input_adl.asm` with
`-march=ez80+full`. The host build substitutes `src/input.c`. `input_auto`
adds the interactive detector to `input`. `input_cli` adds `input`, `cli`
and `decimal` and enables `AGONVEC_INPUT_CLI` in `AGONVEC_CPPFLAGS`. Use
the flags consistently in all sources to agree on `av_cli_args` layout.
The MOS adapter needs `resetJoysticks`, `getJoystickButtons` and
`mos_getkbmap`. AGONRUNTIME-ADDON 0.1.5 supplies these, the direct FatFS
wrappers for `scorestore` and the `__bdivu` helper used by font setup.

The optional [benchmark module](docs/benchmark.md) requires
`CONFIG=development` before inclusion. Make rejects other profiles. It adds
`cli` and `decimal`, and sets `AGONVEC_BENCHMARK` and
`AGONVEC_CLI_OPTIONAL_VALUES` in `AGONVEC_CPPFLAGS`. Apply those flags to
both game and library sources. Guard profile tables, handlers and option
list entries with `#ifdef AGONVEC_BENCHMARK`, including in development builds
that can omit this module.
