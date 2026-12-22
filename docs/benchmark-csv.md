# Benchmark CSV and build provenance

The [numbered file contract](csv.md) applies to all reports. Select
modules through `mk/agonvec.mk`, not by collecting sources from a directory.

| Module | Adds | Purpose |
|---|---|---|
| `csv_wide` | `csv` | Separate U48 decimal and scaled-ratio objects |
| `report_platform` | `csv` | Four compact platform fields and individual token lookups |
| `report_meta` | `report_platform` | 32 build and environment fields, plus an optional startup reader |
| `benchmark_csv` | `benchmark`, `csv_wide`, `report_meta` | Development only; 89 core fields plus one static extension |

`report_platform` and `report_meta` use config **types**. Select `config`
and `mos_env` separately when the application needs their implementations.
Neither reporting layer performs environment reads while emitting a row.

## Numbers

`av_csv_u48` is `{low32, high16}`. `av_csv_wide` writes its unsigned
decimal value. `av_csv_ratio` scales the magnitude by a U16 factor and
optionally by ten for one decimal place, divides by the U48 divisor,
then rounds once. `AV_CSV_FLOOR` truncates the magnitude; `AV_CSV_NEAREST`
rounds ties up. A requested minus sign is applied only to nonzero results.
A zero denominator emits one empty field. Use the absolute difference
and a separate sign for reductions. The byte-limb implementation needs
neither floating point nor native 64-bit division.

## Snapshot and schema 2

Resolve CLI, profile, config and final game rules first. Retain the last
explicit requests before overrides; never infer requests from final values.
With a reference profile, config still resolves descriptive metadata.
Optionally call `av_report_env_read(&env, av_mos_env_read, NULL)` once
before measurement. It copies at most 32 token bytes per declaration:
`AgonVec$MOSVersion`, `AgonVec$VDPVersion`, `AgonVec$EmulatorVersion`,
`AgonVec$HardwareID`. Invalid, missing, truncated or unreadable strings
stay empty. These declarations are independent of one another and of
`platform`, `emulator`, `host_os`, `host_arch`. They do not prove the
running firmware or change a reference classification. Supply `run_utc`
only from a trusted source at run start (`YYYY-MM-DDTHH:MM:SSZ`).

Keep all snapshots alive until the synchronous save returns. The caller
supplies `av_bcsv_job` with `AV_BCSV_HEADER "," GAME_COLUMNS "\n"`, the
exact extension field count, and a fixed stem such as `agonoids-bench-v2`.
Validate the extension header and semantics against golden files. See
the synthetic [AGONOIDS](../tests/adl/ao.c) and [AGONZONE](../tests/adl/az.c)
adapters, their [shared caller](../tests/adl/report_main.h) and the
[independent headers, expected rows and legacy mapping](../tests/host/check_bcsv.py).

`av_benchmark_csv_save` creates one file per started run, after the last
measurement and local result checks. The number of available results,
not the theoretical length of a successful suite, is `row_count` (1–255).
Supply one identified error row for an early failure. Each callback pair
receives the same immutable context and one-based index. `sample` fills a
zero-initialized `av_bcsv_row`; `extra` emits only the game extension.
Return false for a callback failure. One row is live at a time.

- Set `present` for measured numbers, including zero. Use `NULL` for
  absent optional tokens. `*_req` describes explicit inputs; `aspect_config`
  and its origin come from config, `aspect_render` from actual projection.
- Set the final `REFERENCE`, `MODIFIED` or `CUSTOM` classification in
  `run`. Run and measurement each require `OK` without a reason, or
  `ERR`/`ABORTED` with a reason. Keep earlier successful samples intact.
  A local output error can fail the run with all measurements still OK.
  A failed **save** is a separate `av_csv_status` and `av_csv_result`.
  Readers must check repeated run data, index sequence, count and final LF.
- `steps` counts completed updates. `frames` counts `submitted` or
  `confirmed` frames, not visible screen changes. `ticks` is elapsed or
  active MOS time at 120 ticks/s. Average FPS uses frames × 120 / ticks
  with one decimal; rate rules are `floor10` and `nearest10`. Supply
  integer extrema or tenths via `fps_decimals`. Keep `elapsed_ge` windows
  distinct from fixed right-closed `fixed_right` windows. A null rule
  omits the window statistics; zero complete windows is a real count.
- Traffic sums are frame bytes; averages divide by frames, nearest integer.
  Setup times and uploads are separate. Report missing measurements as
  absent, saturation as an error and invalid derived values as absent.
  Pair a genuine simulation end hash with its serialization kind. Other
  signatures belong in their game extension.

## Build provenance

Run `python3 tools/report_build.py build/meta --spec inputs.json` on
every relevant build, before compiling the consumer of `report_build.h`.
Use an explicit manifest of the selected inputs, including headers,
assets, rule files, generator sources and the actual link order. Paths
are relative to the build invocation; component files are relative to
that component's root. The following illustrates a single component:

```json
{
  "components": {
    "agonvec": {
      "root": ".",
      "files": ["mk/agonvec.mk", "src/csv.c", "src/csv_mos.h", "include/agonvec/csv.h"],
      "version": ["include/agonvec/version.h", "AGONVEC_VERSION"]
    }
  },
  "cc": "/opt/agondev-0.23/bin/ez80-none-elf-clang",
  "agondev_config": "/opt/agondev-0.23/bin/agondev-config",
  "sdk_release": "0.23",
  "profile": "development",
  "target": "ez80-none-elf",
  "modules": ["csv"],
  "settings": {"adl": "1"},
  "cflags": ["-Oz", "-DAGONDEV"],
  "link": ["main.o", "csv.o", "libagon.a"]
}
```

For a complete working example see [fixture_build.py](../tests/adl/fixture_build.py)
and [csv.mk](../tests/adl/csv.mk). The consumer can also import `generate`
directly. Depend on the generated header, not the always-run check:
identical bytes preserve timestamps. Include the header in one translation
unit and pass `&report_build` to `av_report_meta`. Use a separate output
directory per program, profile and selection.

- Component keys: `game`, `agonvec`, `runtime` (AGONRUNTIME-ADDON only),
  `ez80math`. Omit uninvolved components. Version sources are a quoted C
  define or a Make assignment. Use the game's version macro,
  `AGONVEC_VERSION`, `AGONRUNTIME_ADDON_VERSION`, `EZ80MATH_VERSION`.
  Missing version sources remain unknown. For a prebuilt archive hash
  the archive as an input; never claim an adjacent checkout as its origin.
- List only build inputs, not local test material. Internal `ERGEBNIS*.md`,
  objects, maps, dependency files and ordinary `build/` and `obj/` outputs
  are excluded. Explicit `generated` input paths can include assets under
  `build/`; never include the metadata output itself. Pin each real Git
  root separately. The generator checks staged, unstaged and nonignored
  untracked inputs and selected Gitlinks. Without a local `.git`, it never
  consults a parent repository. Package the generated `<key>.origin.json`
  and specify its path as `origin` for a source archive. A changed input
  fingerprint marks the recorded base dirty. Without provenance, commit
  and dirty stay unknown.
- Use the actual compiler path. `sdk_release` is the package release
  established by the builder, not `agondev-config --version`. With
  `agondev_config` the prefix, makefile and compiler location are checked.
  Pass ordered `cflags`, optional `object_flags` by logical object/group,
  and ordered `link` arguments. The last optimization and definitions
  are resolved for the compact flag summary. Supply other effective
  switches (HIT, projection, clipping, profiling, relevant linker settings)
  as token-valued `settings`. Use logical paths, or `paths` mapping names
  to additional roots. Keep machine-local paths out of settings.
- `build_flags` is the complete sorted `key=value` summary, including
  `;` separators. Both generator and exporter allow at most **768 ASCII
  bytes** (`AV_REPORT_BUILD_FLAGS_MAX`, excluding NUL). Neither truncates
  tokens. An oversized summary raises `ValueError` during generation or
  `AV_CSV_TOKEN` during export. `build_id` remains 64 lowercase hex digits
  when present. Schema 2, field order and shorter summaries are unchanged.
  Readers with a fixed 384-byte limit must allow the larger field.
- With 768 flag bytes the conservative data-row budgets for the supplied
  AGONOIDS and AGONZONE schemas are **3156** and **3969** bytes including
  LF, respectively. Their headers use 1407 and 2125 bytes including LF.
  The [host boundary test](../tests/host/report_meta.c) budgets 2288 bytes
  for the 89 core values and 742 or 1510 for the extensions, plus one
  separator or LF per field. Recheck new extensions independently. Keep
  one extra byte for NUL; `AV_CSV_LINE_MAX` remains 4095. A short work
  buffer fails with `AV_CSV_SPACE` before writing the affected row.
- `manifest.json` preserves the input SHA-256 values, component states,
  toolchain, sorted modules and ordered arguments. The build ID is SHA-256
  over three byte strings, each prefixed by its unsigned 8-byte big-endian
  length: `agonvec-report-v1`, `build`, and the ASCII-escaped compact JSON
  of the `manifest` member with sorted keys. No timestamp or build counter.
- After naming the final binary, run `python3 tools/report_build.py
  build/meta --artifact build/game.bin`. `game.bin.json` binds byte count
  and SHA-256 to the build ID. No second link or BIN patch is needed.
  The generated CSV `binary_bytes` field stays empty.
