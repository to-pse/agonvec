# agonvec roadmap

The [design](DESIGN.md) defines the constraints. The packages below are
proposals, not public APIs, release dates or a requirement to extract every
candidate. Prefer a tested game-local path when sharing would cost more.

## What exists

The 0.1.10 development tree builds selected sources with agondev 0.23.
Both games use selected modules. Z = AGONZONE (perspective 3D), A = AGONOIDS
(wrapped 2D), S = a **prospective** side-scrolling vector game. Every S
entry is a hypothesis.

| Module | Interface and dependencies | Intended use | ADL evidence |
|---|---|---|---|
| `decimal` | Bounded unsigned field → checked `uint32_t`; independent | Z/A/S, startup and files, both builds | 284 B code |
| `cli` | Option list and `argv` → typed arguments, help/version via writer; adds `decimal`, uses config types only | Z/A/S, startup, both | 918 B code + 186 B constants without optional values |
| `config` | Parsed settings, optional profile and injected reader → snapshot; independent | Z/A/S, startup, both | 1,017 B code + 225 B constants; 45 B snapshot |
| `mos_env` | Name and bounded buffer → value and status; MOS 3+ adapter | Z/A/S as needed, startup, both | 625 B code including lookup bridge |
| `benchmark` | Consumer profile table → effective parameters; optional inline fixed-step state; adds `cli` and `decimal` | Z/A and possibly S, Development only; resolution cold, counting hot | 903 B code + 121 B constants for resolver and options; 9 B per run |
| [`csv`](docs/csv.md) | Bounded writer and numbered create-new export | Both builds, MOS 3 with addon 0.1.2 | 3,413 B isolated increase including synthetic consumer |
| [`csv_wide`, `report_platform`, `report_meta`](docs/benchmark-csv.md) | Independently selected numeric and descriptive fields above CSV | Both builds, outside measurement | 1,290 B wide, 507 B compact or 2,305 B full metadata above CSV |
| [`benchmark_csv`](docs/benchmark-csv.md) | Schema-2 core and game callbacks | Development, after measurement | Synthetic consumers, 4,061 B core above dependencies |
| [`plot`](docs/plot.md) | Caller span and points → bounded absolute/relative PLOT groups; independent | Z/A/S, drawing, both builds | 520 B code; 16 B per writer plus caller buffer |
| [`display`](docs/display.md) | Aspect → 640×480 profile, local distances and anchors; config types only | Z/A/S, setup and drawing, both builds | 53 B initialization plus inline operations; 1 B per profile |
| [`font`](docs/font.md) | Character, height and length → strokes, metrics and aligned origins; inline display anchors only | Z/A/S, setup and drawing, both builds | 240 B code plus inline operations; 426 B constants; 3 B per size |
| [`text`](docs/text.md) | Prepared size and glyph or byte span → direct PLOT list; adds `display`, `font`, `plot` | Z/A/S, setup and drawing, both builds | 1,155 B code; 16 B per prepared size |
| [`text_relative`](docs/text.md#bank-free-relative-programs) | Bank-free glyph programs or cell MOVE + relative strokes; adds `text` | Z/S, setup and drawing, both builds | 844 B code plus shared encoder; up to 108 B output per visible cell |
| [`scores`](docs/scores.md) | Caller storage, initials and score → rank or stable insertion; independent | Z/A/S, score handling, both builds | 624 B code; 5 B per table plus 7 B per place |
| [`scorecodec`](docs/scorecodec.md) | Game ID and byte span ↔ table; adds `scores`, `decimal` | Z/A/S, load and save, both builds | 2,038 B code + 72 B constants; caller buffer |
| [`scorestore`](docs/scorestore.md) | Paths, game ID, table and work span → load source with optional I/O flag or save status; adds `scorecodec`, uses MOS 3 FatFS | Z/A/S, load and save, both builds | 1,616 B code + 6 B constants; 227 B codec inspection plus FatFS wrappers |
| [`clock`](docs/clock.md) | Explicit ticks → bounded fixed steps and phase; independent. Header-only intervals and optional MOS sample | Z/A/S, each sample, both builds | 310 B code; 8 B state |
| [`stats`](docs/clock.md#optional-statistics) | Explicit samples and events → elapsed-window frame and step rates; independent | Z/A/S as needed, both builds | 380 B code; 11 B state and 14 B output |
| [`input`](docs/input.md) | Keyboard map and port word → three masks; inline merge, edges, gate and repeat | Z/A/S, each sample, both builds | 108 B ADL sampler; 3 B sample, 3 B per edge state |
| [`input_auto`](docs/input.md#options-and-interactive-selection) | Observed fire gesture → selected port and/or button count; adds `input` | Z/A/S, optional setup, both builds | 240 B code; 2 B state |
| [`input_cli`](docs/input.md#options-and-interactive-selection) | Two option descriptors; adds `input`, `cli` and `decimal` | Z/A/S, startup, both builds | 259 B code + 156 B constants; 2 B in CLI arguments |
| [`scoreedit`](docs/scoreedit.md) | Explicit levels, key and ticks → three initials and finish reason; adds `scores`, uses inline input and timing | Z/A/S, initials entry, both builds | 732 B code + 44 B constants; 20 B state |
| [`scoreedit_view`](docs/scoreedit.md#optional-vector-view) | Editor, score and tick → bounded vector page; adds `scoreedit` and `text` | Z/A/S, redraw, both builds | 933 B code + 110 B constants; 4,542 B sufficient for output |
| [`vdp`](docs/vdp.md) | Ordered byte spans, swap, bundled or split mode transitions and bounded GP/point fences with optional U32 timing | Z/A/S, both builds | 1,526 B code + 27 B constants; 8 B state, optional 8 B caller timestamps |
| [`resident`](docs/resident.md) | Checked or exclusive banks with automatic GP and batched calls; adds `plot` and `vdp` | Z/A/S, both builds | 1,508 B code + 2 B constants, plus shared support; 9 B per bank |
| [`resident_group`](docs/resident.md#externally-fenced-groups) | Disjoint ranges, cross-range COPY_REF, prepared packets and caller-selected fences; adds `vdp` | Z/S, both builds | 2,577 B code plus shared support; 8 B per group + 7 B per range |
| [`text_fields`](docs/text-fields.md) | Reusable byte spans and padded 32-bit numbers; adds `text` | Z/A/S, both builds | 216 B code, 16 B per field; 325 B code and 25 B per field with resident support |
| [`text_resident`](docs/text-fields.md#resident-setup) | Checked or exclusive relative glyph banks and MOVE/CALL; adds `text_fields` and `resident` | Z/A/S, both builds | 1,380 B code + 62 B constants plus shared encoder; 10, 45 or 47 IDs per bank |
| [`scores_view`](docs/text-fields.md#highscore-page) | Top ten in the current colour; adds `scores` and `text_fields` | Z/A/S, redraw, both builds | 651 B code + 69 B constants; up to 1,968 B output with resident fields |
| [`audio`](docs/audio.md) | Checked voice plan, envelopes, ordered notes and updates with automatic fences; adds `vdp` | A/S, setup and events, both builds | 2,902 B code + 27 B constants, 201 B transport support; 17 B state + 5 B per voice and ≥15 B wire span |
| [`audio_external`](docs/audio.md#external-synchronization) | Caller-controlled submission, explicit IDLE and retrigger, split release; adds `vdp` | Z/S, setup and events, both builds | 3,128 B code + 27 B constants; 22 B state + 5 B per voice and ≥max(15, 5 × count) B wire span |
| [`audio_diagnostics`](docs/audio.md#development-probes) | Cursor barrier, measured GP acknowledgement and checked status, IDLE and PLAY; selects `audio_external` | Z/S, Development only | 741 B above `audio_external`, same owner |
| [`rng`](docs/rng.md#two-words-rng) | Seeded 16-bit draws and multiply-high bounds; independent | A/S, both builds | 152 B code; 4 B per stream |
| [`rng16`](docs/rng.md#one-word-rng16) | One Xorshift16(7,9,8) step returning the new word; independent | Z/S, both builds | 34 B code; 2 B per stream |

These are object or state sizes at `-Oz`, not additive binary forecasts.
`text_relative` and `text_resident` share one encoder (204 B in `text.o`
above the absolute selection). Neither selection requires the other.
The resident selections share `resident_io` (251 B code + 1 B constant)
and cursor support (135 B above `vdp`), with no mutable static data. Enabling
`benchmark` added 1,063 B to the CLI smoke binary including optional-value
support and one extra helper. Using only profiles adds no run-controller
code. See [build selections](BUILD.md) and [run semantics](docs/benchmark.md).

## Development version history

| Version | Change |
|---|---|
| 0.1.10 | Added independent [`rng16`](docs/rng.md#one-word-rng16) with `av_rng16_next` for the AGONZONE transition. The two-word `rng` sequence is unchanged. |
| 0.1.9 | Added [`av_audio_external_ack_gp`](docs/audio.md#development-probes) for Development probes after a confirmed frame GP, without another write or time sample. |
| 0.1.8 | Added [externally synchronized audio](docs/audio.md#external-synchronization) and [Development probes](docs/audio.md#development-probes). Both audio paths share the voice and packet core. Automatic audio API and GP behavior retained. |
| 0.1.7 | Added [bank-free relative text](docs/text.md#bank-free-relative-programs) with a shared resident glyph encoder and [externally synchronized split mode transitions](docs/vdp.md#externally-synchronized-mode-transitions). Absolute text and bundled mode APIs retained. |
| 0.1.6 | Added optional [externally fenced resident groups](docs/resident.md#externally-fenced-groups) and shared resident I/O. Existing bank API, layout and automatic GP retained. |
| 0.1.5 | Optional [measured VDP fences](docs/vdp.md#optional-measured-fences), coherent U32 sampling and first-probe classification. Existing transport layout and ordinary paths retained. |
| 0.1.4 | Optimized the resident text writer. |
| 0.1.3 | Added exclusive resident banks and extended build metadata capacity. |
| 0.1.2 | Accepted CRLF in legacy AGONOIDS score imports. |
| 0.1.1 | Added CSV reporting and benchmark metadata. |
| 0.1.0 | Established the modular source build and initial shared game modules. |

## Candidate module map

Names describe boundaries. All rows except the last are candidates for
both Release and Development. H = hot, C = cold. Costs below are the
resources to budget and measure, not allocations or measured new sizes.
Low-level services may come from the selected runtime. A dependency on a
service does not imply a mandatory runtime package.

| Candidate | Caller supplies → mechanism returns or emits | Dependencies | Users / path | Main cost to measure |
|---|---|---|---|---|
| `clip` | Wide raster segments → visible endpoints or rejection | Display bounds, no projection | Z; A/S only if needed H | Branches, division and endpoint precision |
| `project3d` | Bounded camera coordinates and projection parameters → projected points | Optional ez80math; game selects visibility and models | Z only for now H | Transform cost, intermediate ranges, fallback and scratch |
| `report` | Selected statistics and metadata → bounded rows | Optional `stats`, writer/file adapter | Z first C | Row scratch, integer formatting, storage errors |
| `strip` | Visible interval, period and offset → visible spans and seam positions | None for span math; caller draws | Z/S only if proven H | Seam arithmetic, visible vertices and clipping |
| Development capture | Optional measurement windows and comparisons around existing code | `benchmark` plus selected sample sources | Z/A if needed H+C, Development only | Instrumentation overhead and capture storage |

Keep related operations together until a cost justifies splitting them.
In particular, keep one font dataset including punctuation, one
score codec with two legacy readers, and one transport owner. Keep graphics
independent of sound, projection, file access and statistics. Compose simple
menus and initials entry from text and input first. Keep page choreography,
particles, terrain, parallax rates, RNG stream selection and model programs in games.

## Proposed delivery order

Each numbered item ends with a reviewable result. Check the affected
selection and cost using the [evidence rules](DESIGN.md#evidence-for-future-changes).
Start with direct, host-checkable output. It supplies the reference for
residency and avoids making the first font work depend on a live VDP.
Scores and input can proceed independently of the graphics sequence.

### M1 — Shared production paths ready for adoption

| Order | Work and prerequisite | Exit check |
|---|---|---|
| 09 · done | Bounded display-list writer and direct PLOT primitives. | Host and ADL emulator checks passed for reference bytes, signed limits, capacity, reuse and pen tracking. ADL packing costs compared statically. |
| 10 · done | Display geometry and anchors, independent of transport. | Host and ADL emulator checks passed for both aspects, rounding, common origins, bounds and PLOT bytes. |
| 11 · done | Common font data and logical layout, using 10 for anchors. | All 48 paths matched on host. Host and ADL emulator checks passed for metrics and alignment. Compared ASCII and packed links. |
| 12 · done | Direct glyph and line output on 09–11. | Host checks matched all paths at both aspects and heights 6…72. RUNBIN checked bytes, dots, pen and rollback. Maximum 102 B per glyph. |
| 13 · done | Independent highscore tables with 1…255 places. | Host reference sequences and RUNBIN top ten passed for stable ties, positive 32-bit scores, eviction, initials and storage bounds. |
| 14 · done | Both legacy readers and AGONVEC version 1 reader/writer on 13 + `decimal`. | Host and RUNBIN checked imports, game identity, exact bytes and error handling. Failed reads preserve the table. |
| 15 · done | MOS score persistence on 14. | Host fault injection and disposable MOS files verified load priority, read-back, backup rotation and recovery. No power-loss guarantee. |
| 16 · done | MOS ticks, intervals, bounded fixed steps and optional elapsed-window rates. | Host reference sequences and RUNBIN checked wrap, phase, pause, overload and rate counters. Live MOS samples advanced in Fab. |
| 17 · done | Parallel keyboard and two joystick masks, two fire buttons, optional CLI and interactive selection. Games choose fallback actions. | Host and RUNBIN checked port combinations, ambiguity, edges across zero/multiple updates, gates and repeat. Fab GPIO readings do not establish physical wiring. |
| 17a · done | Standalone [interactive input test](docs/input.md#interactive-test) for raw GPIO, physical masks, merged edges and detection. | Fab CLI checked startup, restart and Esc return to MOS. Visual and physical controller checks remain manual. |
| 18 · done | Shared initials editor on 13, 16 and 17, optional direct vector layout. | Host and RUNBIN checked `AAA`, editing, repeat, one-shot confirmation, 15-second inactivity timeout and PLOT output at both aspects. |
| 19 · done | Ordered VDP transport, synchronization and mode lifecycle using inline timing from 16. | Host and RUNBIN checked binary spans, early flush, GP wrap, drain, mismatch, bounded timeout and cleanup. Fake VDP lacks point replies and real display output. |
| 20 · done | Optional resident paths on 19, with explicit ID banks and COPY_REF. | Host and RUNBIN fixtures checked conflicts, partial setup, reverse cleanup, expanded drawing and pen continuation. `residenttest` is ready for manual graphical checks. |
| 21 · done | Reusable fields, resident glyphs and one direct/resident score layout. | Host and RUNBIN checked expanded geometry, both aspects, decimal limits, table bounds and cleanup. `texttest` is ready for manual comparison including the editor. |
| 22 · done | Ordered audio packets and checked channel setup on 19. | Host and RUNBIN checked partial ownership, mute, catch-up order, concurrent sounds, burst and cleanup. `audiotest` is ready for listening checks. |
| 23 · done | Optional game RNG with caller-owned streams. | Host period check and matching host and RUNBIN vectors for seeds, state, draws and bounds. |
| M1 gate | Integration readiness: pin compatible revisions and exercise the selected paths in small consumer fixtures. | Both builds have bounded memory and clear ownership. Record comparable reference inputs, presentation paths, failure cases and target controls before replacing game code. |

Preserve each game's random sequence and range mappings during migration.
AGONOIDS uses `rng`. For AGONZONE, `rng16` matches all 65,536 input
words on host and ADL. Verify seed derivation, stream separation and draw
order in the consumer before replacing its local generators.

M1 needs working text and recoverable scores as well as a viable direct
and resident path. It does **not** require a universal renderer or a new
benchmark suite. Before migration, ensure the existing Development controls
can identify the profile, effective seed and budget, completed steps, stop
reason, selected path and relevant game hashes. Use existing game reports
and fixtures. A transport error must invalidate the observation even when
the step controller already says complete. Do not silently relabel a fallback.

### M2 — Integrate AGONZONE first

Z already has both aspects, direct and resident references, a comparable
runtime subset, confirmed-frame tests and separate builds. It can expose
transport or layout mistakes without changing a 2D world's dimensions.

1. **24 — Freeze controls and connect startup.** Pin the three libraries as
   needed. Verify the runtime link separately from CLI/config adoption.
   Adapt Development profiles and existing suite checks. Preserve normal
   Release session statistics. Cap the simulation batch by the remaining
   budget and credit only actual updates, including a partial final batch.
2. **25 — Replace the drawing boundary.** Compare direct output first, then
   transport, residency and the existing model programs in small changes.
   Check Z's stationary reference in both aspects, early sends, busy IDs
   and failed confirmations. Leave projection specialized unless a measured
   `clip` or `project3d` extraction passes its own equivalence check.
3. **26 — Adopt common text, scores, input and sound one boundary at a
   time.** Preserve HUD cells, overlays, initials, entry gating, audio
   timing and demo behavior. Check seeded PLAY and the existing session
   output. Remove superseded code at each accepted boundary.
4. **27 — Accept Z.** Compare both builds, both aspects, direct/resident
   equivalence, simulation and input hashes, confirmed windows, traffic,
   longest frames, stack and binary deltas against matching controls.

### M3 — Integrate AGONOIDS

1. **28 — Capture a matching 0.2.1 control.** Preserve 4:3 wave 1 and wave
   10 workloads before edits. Older renderer timings are not a substitute.
   Adopt common CLI and scores before switching runtime: remove the old
   score conversion and duplicate helpers. Check the link separately.
   Move fixed-tick benchmark controls to Development only.
2. **29 — Migrate at 4:3.** Replace direct packing, owned resident paths,
   text, input and audio incrementally. Preserve precomputed angles, Q8
   rounding, HUD, selected port, collision behavior and submission semantics.
   Evaluate a different completion strategy only as a separate experiment.
3. **30 — Validate widescreen separately.** Decide logical width and seam
   rules first. Update world, collision and autopilot bounds consistently;
   verify local shapes, anchors, extreme HUD counts, wrapping and a separate
   wide reference. Recheck the 4:3 control. Remove obsolete paths.

### M4 — Consolidate and prepare releases

**31.** Reconcile only the duplication still demonstrated by both migrations.
Decide whether optional statistics, reporting or a small measurement adapter
earn a common home. Keep submission and confirmation labels distinct.
Validate the shared benchmark CSV schema during integration. Defer histogram
suites, renderer comparisons and replay tools until needed; retain working
game-local reports meanwhile.

**32.** Verify selected and excluded modules, dependency revisions, map
contents, reproducible clean builds, stack margins and game acceptance on
matching targets. Prepare versioned source snapshots and build instructions
for each library and consumer. Release preparation is separate from publishing.

### M5 — Validate a third consumer (provisional)

**33.** Start with a small 2D selection and one visible terrain strip.
Check clipping, seams, fractional horizontal motion, distinct layer speeds,
input with separate actions and worst-case wire traffic. Compare with Z's
cyclic panorama before extracting any strip arithmetic. Add no camera,
layer graph, terrain generator or particle engine on speculation.

## Decisions still open

- **Before text adoption:** select sizes and prepared captions per consumer.
- **Before 17–22:** verify second-button availability on target hardware;
  determine ID ranges, upload budgets, audio channel plans and acceptable
  fallback per consumer. A header bit alone is not a hardware guarantee.
- **Before each migration:** choose reference locks, audio and autopilot
  requirements, workload hashes and acceptable performance deltas. Consider
  moving the private MOS lookup bridge into the runtime only if it can
  provide the same checked interface without forcing a new dependency.
- **After two consumers:** revisit optional projection, statistics, UI and
  reporting boundaries using actual costs. A third consumer may change the
  case for a helper; it does not determine today's public API.

## Perspektivische Themen

These are long-term options. None is a prerequisite for current library
development, game integration or publication.

- Consolidate the Agon development platform with reproducible compiler
  regression tests, documented runtime and toolchain dependencies, license
  clarification and investigation of suspected MOS, VDP and emulator bugs.
- Report confirmed defects to the respective upstream projects and contribute
  regression tests and suitable patches.
- Write a concise **Vector Game Development Guide** in English using AGONZONE
  and AGONOIDS to illustrate architecture and library use. Consider including
  a minimal example project.
- Explore framebufferless VDP rendering for real-time text mode, vector
  graphics and combined layers. Start with architecture experiments and
  workload analysis in an emulator.
- Evaluate configurable scanline and band buffers, ring buffers, load
  balancing and ESP32 cost models. Build a hardware prototype only if the
  feasibility study supports it.
