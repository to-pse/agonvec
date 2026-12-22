# agonvec roadmap

The [design](DESIGN.md) defines the constraints. The packages below are
proposals, not public APIs, release dates or a requirement to extract every
candidate. Prefer a tested game-local path when sharing would cost more.

## What exists

The 0.1.0 development tree builds selected sources with agondev 0.23.
Neither game has migrated. Z = AGONZONE (perspective 3D), A = AGONOIDS
(wrapped 2D), S = a **prospective** side-scrolling vector game. Every S
entry is a hypothesis.

| Module | Interface and dependencies | Intended use | ADL evidence |
|---|---|---|---|
| `decimal` | Bounded unsigned field → checked `uint32_t`; independent | Z/A/S, startup and files, both builds | 284 B code |
| `cli` | Option list and `argv` → typed arguments, help/version via writer; adds `decimal`, uses config types only | Z/A/S, startup, both | 918 B code + 185 B constants without optional values |
| `config` | Parsed settings, optional profile and injected reader → snapshot; independent | Z/A/S, startup, both | 1,017 B code + 225 B constants; 45 B snapshot |
| `mos_env` | Name and bounded buffer → value and status; MOS 3+ adapter | Z/A/S as needed, startup, both | 625 B code including lookup bridge |
| `benchmark` | Consumer profile table → effective parameters; optional inline fixed-step state; adds `cli` and `decimal` | Z/A and possibly S, Development only; resolution cold, counting hot | 903 B code + 121 B constants for resolver and options; 9 B per run |

These are object or state sizes at `-Oz`, not additive binary forecasts.
All five objects or object groups have zero mutable static data. Enabling
`benchmark` added 1,063 B to the CLI smoke binary including optional-value
support and one extra helper. Using only profiles adds no run-controller
code. See [build selections](BUILD.md) and [run semantics](docs/benchmark.md).

## Candidate module map

Names describe boundaries. All rows except the last are candidates for
both Release and Development. H = hot, C = cold. Costs below are the
resources to budget and measure, not allocations or measured new sizes.
Low-level services may come from the selected runtime. A dependency on a
service does not imply a mandatory runtime package.

| Candidate | Caller supplies → mechanism returns or emits | Dependencies | Users / path | Main cost to measure |
|---|---|---|---|---|
| `plot` | Destination span, pen and ordered points → whole PLOT groups or no-space result; direct absolute and relative paths | None | Z/A/S H | Caller list, pen state, instructions per edge, bytes per path |
| `display` | Raster and aspect → anchors, local offsets, clip bounds | Typed settings, no resolver link | Z/A/S C+H | Small profile, rounding and per-point cost |
| `font` | Selected constant strokes, size and string → glyphs, advances, width and aligned origins | None for metrics | Z/A/S C+H | Constant tables and lookups; no upload or frame buffer |
| `text` | Positioned glyphs → relative strokes, direct captions or upload bytes | `font`, `plot`, `display`; residency optional | Z/A/S C+H | Worst glyph, setup work and repeated HUD traffic |
| `clock` | Tick samples and previous phase → elapsed time, due updates and remainder | None for arithmetic; caller reads time | Z/A/S H | Per-clock state, wrap and catch-up cost |
| `vdp` | Explicit byte spans, video setup and frame boundaries → send, swap, drain, status | MOS/VDP services, clock samples | Z/A/S C+H | Batch size, pending echo, blocking time; no mandatory replay area |
| `resident` | Owned ID ranges and prepared groups → upload, call, update, release | `vdp`; uses list operations where needed | Z/A/S if beneficial C+H | ID bookkeeping, VDP memory, upload and wire savings |
| `scores` | Caller table, capacity, initials and score → rank or stable insertion | None | Z/A/S C | Capacity × entry size, bounded shifts |
| `score_io` | Game identity, paths and table → verified import/save and recovery status | `scores`, `decimal`; isolate MOS file calls from byte codec | Z/A/S C | Staging, validation scratch, worst save stack and SD operations |
| `input` | Keyboard and two port samples, previous masks → levels, edges and release gates | Key map and GPIO for sampling only | Z/A/S H | Per-source masks and polling rate |
| `audio` | Owned channel plan, ordered commands → bounded setup, packet bytes and cleanup | `vdp` transport and low-level audio services | Z/A/S C+H | Ownership, peak event burst and UART traffic |
| `clip` | Wide raster segments → visible endpoints or rejection | Display bounds, no projection | Z; A/S only if needed H | Branches, division and endpoint precision |
| `project3d` | Bounded camera coordinates and projection parameters → projected points | Optional ez80math; game selects visibility and models | Z only for now H | Transform cost, intermediate ranges, fallback and scratch |
| `stats` | Explicitly submitted or confirmed samples → labeled counters and windows | Tick values, no benchmark or file dependency | Z/A, S if requested H+C | Counter widths, optional bins, reporting cost |
| `report` | Selected statistics and metadata → bounded rows | Optional `stats`, writer/file adapter | Z first C | Row scratch, integer formatting, storage errors |
| `strip` | Visible interval, period and offset → visible spans and seam positions | None for span math; caller draws | Z/S only if proven H | Seam arithmetic, visible vertices and clipping |
| Development capture | Optional measurement windows and comparisons around existing code | `benchmark` plus selected sample sources | Z/A if needed H+C, Development only | Instrumentation overhead and capture storage |

Keep related operations together until a cost justifies splitting them.
In particular, start with one font dataset plus selectable extras, one
score codec with two legacy readers, and one transport owner. Keep graphics
independent of sound, projection, file access and statistics. Compose simple
menus and initials entry from text and input first. Keep page choreography,
particles, terrain, parallax rates, RNG sequences and model programs in games.

## Proposed delivery order

Each numbered item ends with a reviewable result. Check the affected
selection and cost using the [evidence rules](DESIGN.md#evidence-for-future-changes).
Start with direct, host-checkable output. It supplies the reference for
residency and avoids making the first font work depend on a live VDP.
Scores and input can proceed independently of the graphics sequence.

### M1 — Shared production paths ready for adoption

| Order | Work and prerequisite | Exit check |
|---|---|---|
| **09** | **Bounded display-list writer and direct PLOT primitives.** No device I/O. Use the existing six-byte encoding and a caller span. | Compare exact bytes against both games for MOVE, DRAW, relative paths and pen continuation. Exercise exact fit, short buffer, retry after flush and signed coordinates. Check ADL cost against direct packing. |
| 10 | Display geometry and anchors, independent of transport. | Both aspects on the same raster; test negative offsets, edges, shared origins and rounding without drift. No world-size decision. |
| 11 | Common font data and layout, using 10 for aspect-aware positioning. | Compare every shared character by identity, A punctuation, spaces, fallback, empty text, all used sizes, width and horizontal/vertical anchors. Compare constant footprints. |
| 12 | Glyph and caption emission on 09–11. | Match direct expanded strokes, large dots, pen and alignment for title, HUD and score examples. Bound worst-case output; no per-frame font conversion requirement. |
| 13 | Score table and insertion, independent of graphics. | Configurable capacities, stable ties, nonzero scores, full table and initials validation. No file or eligibility logic. |
| 14 | Legacy readers and one new writer on 13 + `decimal`. Agree on the versioned format first. | Both legacy fixtures and new round trip; reject bad order, range, counts, truncation where detectable and foreign game identity. No legacy writes. |
| 15 | MOS score persistence on 14. | Fault-inject short I/O, invalid primary, usable backup or temporary file, failed renames and failed restoration. Verify with disposable target files and bound scratch use. |
| 16 | Elapsed ticks and bounded step calculation. | Wrap, zero and multiple updates, catch-up cap, pause and retained phase with synthetic samples. No loop or automatic clock polling. |
| 17 | Keyboard and two independent joystick sources. | Verify simultaneous presses, both fire bits where supported, A port selection, Z merged input, release gates, repeat and zero/multiple-update frames. |
| 18 | Ordered VDP transport and mode lifecycle on 09, with tick handling from 16. | Reproduce submission-only and confirmed paths separately. Verify early flush, drain, timeout, mismatch and cleanup before adding resident traffic. |
| 19 | Optional resident paths on 18. | Probe busy IDs, partial upload, cleanup, direct fallback and identical expanded drawing including final pen. Keep Z-specific mutable programs local initially. |
| 20 | Bind text from 12 to 19; exercise score-page and initials layouts using 13 and 17. | Compare direct and resident text, changed digits, selection marker and large pages. Keep game-specific idle behavior and HUD caches. |
| 21 | Small audio channel and packet layer on 18. | Verify ownership, failed initialization, mute, retrigger order across catch-up, stop and exit. Check peak traffic together with geometry. |
| 22 | Integration readiness: pin compatible revisions and exercise the selected paths in small consumer fixtures. | Both builds have bounded memory and clear ownership. Record comparable reference inputs, presentation paths, failure cases and target controls before replacing game code. |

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

1. **23 — Freeze controls and connect startup.** Pin the three libraries as
   needed. Verify the runtime link separately from CLI/config adoption.
   Adapt Development profiles and existing suite checks. Preserve normal
   Release session statistics. Cap the simulation batch by the remaining
   budget and credit only actual updates, including a partial final batch.
2. **24 — Replace the drawing boundary.** Compare direct output first, then
   transport, residency and the existing model programs in small changes.
   Check Z's stationary reference in both aspects, early sends, busy IDs
   and failed confirmations. Leave projection specialized unless a measured
   `clip` or `project3d` extraction passes its own equivalence check.
3. **25 — Adopt common text, scores, input and sound one boundary at a
   time.** Preserve HUD cells, overlays, initials, entry gating, audio
   timing and demo behavior. Check seeded PLAY and the existing session
   output. Remove superseded code at each accepted boundary.
4. **26 — Accept Z.** Compare both builds, both aspects, direct/resident
   equivalence, simulation and input hashes, confirmed windows, traffic,
   longest frames, stack and binary deltas against matching controls.

### M3 — Integrate AGONOIDS

1. **27 — Capture a matching 0.2.1 control.** Preserve 4:3 wave 1 and wave
   10 workloads before edits. Older renderer timings are not a substitute.
   Adopt common CLI and scores before switching runtime: remove the old
   score conversion and duplicate helpers. Check the link separately.
   Move fixed-tick benchmark controls to Development only.
2. **28 — Migrate at 4:3.** Replace direct packing, owned resident paths,
   text, input and audio incrementally. Preserve precomputed angles, Q8
   rounding, HUD, selected port, collision behavior and submission semantics.
   Evaluate a different completion strategy only as a separate experiment.
3. **29 — Validate widescreen separately.** Decide logical width and seam
   rules first. Update world, collision and autopilot bounds consistently;
   verify local shapes, anchors, extreme HUD counts, wrapping and a separate
   wide reference. Recheck the 4:3 control. Remove obsolete paths.

### M4 — Consolidate and prepare releases

**30.** Reconcile only the duplication still demonstrated by both migrations.
Decide whether optional statistics, reporting or a small measurement adapter
earn a common home. Keep submission and confirmation labels distinct.
Defer shared CSV schemas, histogram suites, renderer comparisons and replay
tools until needed; retain working game-local reports meanwhile.

**31.** Verify selected and excluded modules, dependency revisions, map
contents, reproducible clean builds, stack margins and game acceptance on
matching targets. Prepare versioned source snapshots and build instructions
for each library and consumer. Release preparation is separate from publishing.

### M5 — Validate a third consumer (provisional)

**32.** Start with a small 2D selection and one visible terrain strip.
Check clipping, seams, fractional horizontal motion, distinct layer speeds,
input with separate actions and worst-case wire traffic. Compare with Z's
cyclic panorama before extracting any strip arithmetic. Add no camera,
layer graph, terrain generator or particle engine on speculation.

## Decisions still open

- **Before 11–12:** constant path encoding and optional subsets versus
  decoder cost; select sizes and precompiled captions per consumer.
- **Before 14–15:** new file identifier, game discriminator, integrity and
  end marker, path migration, oversized imports and recovery after failed
  replacement. Preserve readable originals and never write a legacy format.
- **Before 17–21:** verify second-button availability on target hardware;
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
