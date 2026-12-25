# agonvec design

agonvec supplies small C building blocks for vector games on the eZ80 in
ADL mode, targeting MOS 3.0 or later. **The game owns the loop.** It chooses
when to sample input, advance the world, draw, submit, wait and stop.
The library does not schedule game callbacks or prescribe a world model.

These are design constraints. The [roadmap](ROADMAP.md) distinguishes
available modules from candidates and describes how to validate them.
See also the [startup and metadata commitments](docs/architecture.md).

## Efficiency comes first

Prefer a direct, specialized path over a more general interface that costs
meaningful time or space. Share a representation or an operation when it
helps both callers; leave different algorithms separate. A common interface
is not a reason to run both algorithms or convert between two copies of a
scene. Compare against the specialized implementation doing the same work.

| Path | Design rule |
|---|---|
| Hot: per vertex, glyph, event, step or frame | Use bounded contiguous data, direct calls and simple loops. Select variants outside the inner loop. No generic event bus, virtual renderer, function pointer per point or mandatory instrumentation. Inspect the generated code where it matters. |
| Cold: startup, profile selection, setup, save/load, reports | Prefer small checked functions. An injected reader or output callback is appropriate here. Validate once before narrowing or entering a fast path. Bound scratch space and handle partial initialization. |
| Development: fixtures, benchmarks, capture | Reuse the production algorithms. Compile out probes, scenarios, profile data and measurement storage when not selected. Keep measurement overhead out of control runs. |

- No mandatory heap. The caller owns state, buffer capacity and lifetime.
  Keep immutable data constant. Account for stack, alignment and the peak
  of simultaneously live buffers. Reuse scratch only across disjoint lifetimes.
  Avoid intermediate lists, repeated transforms and unnecessary copies.
- Choose 8-, 16- or native 24-bit values where the **intermediate** range,
  sign and rounding permit. Use 32 or 64 bits only when justified, for
  example a 32-bit step budget. Check C promotions on ADL as well as the
  host. Prefer fixed point for time-critical math; specify units, scale,
  truncation, overflow bounds and a safe wider path.
- Keep tight kernels replaceable behind narrow contracts. Compare inlining
  with reuse of one function body at real call sites. Preserve a reference
  implementation and test vectors. Use assembly only for a demonstrated
  benefit, with calling convention and ranges documented.
- Optimize the whole frame: eZ80 work and memory access, list construction,
  bytes and bursts on the wire, transmission/backpressure, VDP execution,
  synchronization and residual wait. Resident commands can save bytes
  without saving VDP draws. More CPU work can pay for itself on the wire;
  fewer CPU instructions do not by themselves establish a faster game.

## Ownership and dependencies

| Owner | Public boundary | Outside that boundary |
|---|---|---|
| **ez80math** | Integer projection and fixed-point kernels in `<ez80math.h>`: `ezm_project`, `ezm_project_signed12`, Q14 and product helpers. Link the selected archive after its callers. | No camera, clipping policy, models or game types. Callers must establish input ranges **before** narrowing. |
| **agonruntime-addon** | A selected agondev-compatible runtime: startup, static exit handling, compiler helpers, supported integer formatting and low-level MOS, VDP and GPIO access. The application chooses its runtime once. | No frame policy, input mapping, score format or game loop. It is a subset, not a full libc. Do not mix startup objects, duplicate helpers or rely on undeclared archive fallbacks. |
| **agonvec** | Typed startup settings and optional arcade, drawing and transport mechanisms. Interfaces use bounded spans, small values and caller-owned state. | No game headers, implicit companion-library linkage or automatic platform detection. |
| **Game** | Build selection, profiles, RNG streams, simulation, physics, collision, AI, models, levels, camera choices, controls, sound design, scenes and qualification rules. | Does not need its own copy of an adopted common mechanism. |

The application selects source modules via [the explicit manifest](mk/agonvec.mk).
Dependencies flow from consumers to mechanisms, never back into games.
Keep arithmetic, layout and byte generation usable without hardware I/O.
An ADL adapter may require low-level services without requiring a particular
runtime package. AGONZONE selects ez80math for its own projection and
fixed-point arithmetic. AGONOIDS does not require it. Standalone fixtures
can use the SDK runtime or an explicitly selected addon independently of
the game link.

Group operations that share state, lifetime and consumers. Split off a
backend, dataset or optional feature when its inclusion would otherwise
force unused code, RAM or a dependency into a smaller game. Use explicit
source lists and selection-specific output directories; do not rely on
linker garbage collection. Header-only helpers are suitable for small
operations whose cost belongs to their call sites. No fixed binary ABI.
Consumers check versions and record full commit IDs for the external
source trees. Ship matching complete Git source archives with releases.
See [consumer integration](BUILD.md#consumer-makefile).

## Startup, simulation and measurement

Parse supported [CLI options](docs/cli.md) before environment access.
Resolve any Development [benchmark profile](docs/benchmark.md) before
[configuration](docs/config.md). Explicit settings override valid environment
values, then compiled defaults apply. Reference runs use a non-null config
profile: skip environment settings but retain descriptive metadata. Platform,
emulator, host OS and architecture are independent declarations. Metadata
must not affect execution, measurement decisions or deterministic hashes.

Keep three events distinct: a completed simulation step, a submitted frame
and a confirmed frame. None implies physical scanout. A frame may contain
zero or many updates. The game accounts for completed updates, even across
round restarts, and controls input sampling and catch-up. Do not consume a
press twice or lose it on a frame with no update.

`benchmark` is opt-in and Development-only. Explicit Release selection is
a build error. Release must contain no benchmark strings, profiles, capture
buffers or instrumentation. Ordinary optional play statistics may ship in
Release without linking `benchmark`. They consume events already known to
the game, not a second timing loop. Use the same production mathematics,
rendering and simulation in both builds.

## Drawing and transport contracts

These constraints guide future graphics work; they do not declare new APIs.

1. **Coordinates.** Separate world, camera, logical layout and raster space.
   Support 4:3 and 16:9 natively, default 4:3. Both current games target
   the 640×480 mode 129 raster. On a stretched 16:9 display, compensate
   local X distances by 3/4 about the chosen anchor. Perspective must
   account for aspect before division. Clip while coordinates still fit;
   never apply a second global correction to finished commands. A wrapped
   2D world and a 3D camera do not share world bounds.
2. **Display lists.** Write into caller storage with an explicit length.
   Reserve a complete command group before writing; report insufficient
   space without a partial operation. Let the caller flush or choose a
   fallback. Preserve pen continuity across a pure flush, invalidate cached
   state after unrelated drawing. Keep direct PLOT output as the reference.
3. **Residency.** Make uploads optional. Claim complete buffer IDs before
   use, protect foreign IDs, fence setup, unwind partial ownership and
   release views before sources. Choose a fallback before sending any part
   of an update. Compare expanded output, ordering, color, final pen and
   subsequent drawing. Report a forced benchmark path that was unavailable.
4. **Transport.** Coordinate geometry, UI and audio on one ordered stream.
   Separate submission from completion strategy. For General Poll, one
   owner, at most one pending echo, expected previous byte plus one modulo
   256. MOS owns the response byte. Drain before the next transmission
   (including early flush or audio), at boundaries and on exit, even with no
   new drawing. Bound waits by time and polls; stop on mismatch or timeout.
   Do not retry an ambiguous stream, fall back mid-frame or credit a failed
   confirmation. Charge remaining wait once to the frame it completes.

## Shared text and score contracts

**Vector text.** Keep three layers: constant glyph paths, device-independent
metrics and positioning, then output into the selected drawing path. Preserve
the existing top-origin 4×6 strokes, lifts, centered dots and punctuation.
Use character identity rather than a VDP bank index. Make extra glyphs and
uploaded sizes selectable. Spaces advance without drawing. Preserve each
consumer's missing-character rule.

Measure and draw with the same integer metrics. For current monospaced text
of height `h`, advance is `floor(5h/6) + 2`; width is zero for an empty
string, otherwise `(length - 1) * advance + floor(4h/6)`. This is layout
width, not an ink bounding box. Support left/center/right and top/middle/
baseline placement from a shared logical anchor. Round each origin from
that anchor rather than accumulating rounded advances. Apply aspect to
local points before forming deltas. Avoid decoding and rescaling static
captions every frame. Reuse the same geometry for direct output and optional
resident programs; HUD content and caching policy stay with the game.

**Highscores.** Separate ranking, file validation and storage from the
initials editor and presentation. The game decides eligibility. Use a
caller-sized table, positive 32-bit scores, descending order and stable
ties. Insert after equal scores if space permits, dropping only the last
entry when full. Preserve three-character initials, including spaces, for
the existing games. Keep input timing and name selection outside storage.

Read both historical formats, but write only `AGONVEC-HIGHSCORES-1`.
Scope imports and paths to the game. Validate identifiers, complete records,
names, order, count, terminators and numeric bounds with the existing
`decimal` parser before publishing a table. An I/O error is not proof of
absence. Preserve the last known good copy through temporary write, close,
read-back, rotation and recovery. Report an unsaved in-memory score separately
from successful persistence. Do not assume power-loss atomicity under MOS.
The [codec](docs/scorecodec.md) defines the file formats. The
[store](docs/scorestore.md) can report earlier read errors separately
from the recovered source. The game decides whether to inhibit saving.

## Evidence for future changes

For code changes, record the affected target, compiler, flags, selection
and comparable workload. Reuse existing fixtures and baseline data.

- Compare `.text`, `.rodata`, `.data`, `.bss`, actual linked binaries,
  caller storage, scratch and stack. Inspect maps and extra runtime helpers.
  Separate test costs from module costs and local frames from peak usage.
  Demonstrate absence of unselected code, strings, data and probes.
- For hot paths, inspect ADL disassembly when relevant. Check arithmetic,
  calls, spills and branches. Measure affected performance on equivalent
  work, separating setup, steady state, logical and transmitted bytes,
  audio, wait and long frames. Record platform and firmware. Host tests and
  emulator instruction counts do not establish hardware timing.
- Check only affected components and boundaries. Use host fixtures for
  logic and failures, ADL execution for target-sensitive cases and paired
  target measurements for performance-sensitive changes. Identify builds
  separately from executed tests. Resolve unexplained regressions before
  replacing a specialized path. Documentation and low-risk cold-path
  changes do not require a timing campaign or full regression suite.
