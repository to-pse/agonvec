# Development handover — agonvec 0.1.11

Start with the [module guide](README.md#module-guide), [build contract](BUILD.md#consumer-makefile)
and [design constraints](DESIGN.md). The [changelog](ROADMAP.md#development-version-history)
tracks library changes. Consumer pins are updated separately.

## Current integration

New in 0.1.11: [av_scorestore_load_ex](docs/scorestore.md#detecting-io-errors-during-recovery)
reports any read-side I/O error among the copies actually tried, including
before a successful fallback. Use a separate caller-owned `bool` to gate
saving until the next load. The old entry point passes `NULL`. The host
fixture checks both paths and their I/O order. Before the version bump,
`store15` passed with addon 0.1.5 under MOS 3.0.2 on disposable FAT16
and HostFS media.

Both games already integrate selected modules but predate this interface:

- AGONOIDS 0.2.2 uses agonvec 0.1.4, automatic audio, resident text and
  `rng`. When updating, include `resident_io.o` in header rules, track
  `src/resident_internal.h` and `src/audio_internal.h` in both dependencies
  and provenance. Include `config.h` and `env.h` for display and text
  users. Development `main.o` also needs `benchmark_csv.h`, `csv.h`,
  `csv_wide.h`, `mos_env.h`, `report_meta.h` and `report_platform.h`.
- AGONZONE 0.2.0's integration branch uses agonvec 0.1.10, measured VDP
  fences, resident groups, relative text, external audio, `rng16` and
  `scoreedit`. Replace its load-time FatFS observer with the new flag
  when updating the game. Keep write protection in the game.

Both use AGONRUNTIME-ADDON 0.1.5. Only optimized AGONZONE also uses
ez80math 0.1.10. Verify the selected revisions and actual link maps on
adoption. The isolated comparisons below are historical, not acceptance
results for the new pins.

## Earlier additions and isolated consumer comparisons

Since 0.1.10, select [`rng16`](docs/rng.md#one-word-rng16) for the
AGONZONE Xorshift16(7,9,8) transition. `av_rng16_next` advances one
caller-owned word once and returns the new word. Zero stays zero.
Keep seed derivation, byte selection, range mapping and draw order in
the game. The ADL routine uses 34 B of code and no temporary stack.
The shared `rng23` fixture checks all 65,536 inputs when `rng16` is selected.

The isolated agonvec 0.1.10 pin check in AGONOIDS kept `rng_adl.o` byte-identical
and omitted `rng16_adl.o` in both profiles. The longer version string
added one byte in Release and two in Development (CLI and build metadata).
DATA, BSS and runtime membership stayed the same. This was a link check.

Since 0.1.9, [`av_audio_external_ack_gp`](docs/audio.md#development-probes)
lets Development probes use an already confirmed frame GP without another
write or time sample. Pass the measured drain result after frame accounting.
The caller must ensure the GP request followed the last audio write on the
same transport, no later audio write intervened and replies are unambiguous.
Keep the cursor barrier for stop and busy checks.

The isolated agonvec 0.1.9 pin check in AGONOIDS produced byte-identical link maps,
`audio.o` and `vdp.o` in both profiles compared with 0.1.8. Only version
and build identity bytes changed in the binaries. This was a link check;
the W1 results below are from 0.1.8.

Since 0.1.8: select [`audio_external`](docs/audio.md#external-synchronization)
when the caller owns the fences and the submission window. Use the same
`av_vdp` as graphics. Complete measured GP explicitly before I/O, start
on a quiet reply stream and release even after a partial setup. After
a local reply fault keep audio off; a late reply has no sequence number.
Reserve at least `max(15, 5 * count)` bytes in the caller's wire span.
Development can select `audio_diagnostics` for checked probes. Use
`audio30` for packet, timing and cleanup checks. Keep `audio` for
automatic GP and flushing. Both selections need `src/audio_internal.h`
in manual header dependencies and build provenance.

The isolated agonvec 0.1.8 pin check in AGONOIDS linked only automatic audio.
Both binaries grew by 23 B over 0.1.7. W1 with sound matched all states,
MOS packets, audio state samples and benchmark values apart from build identity.
The 239 PLAY calls on stopped slots and 471 retriggers account for all
3,311 extra instructions in the measured window. Peak stack including
CSV stayed at 1,215 B.

Since 0.1.7: select [`text_relative`](docs/text.md#bank-free-relative-programs)
for prepared glyph bytes or a cell MOVE followed by relative strokes.
Use `AGONVEC_CPPFLAGS` throughout. `text_resident` shares the encoder in
`text.o` without linking `text_relative.o`. Keep `text` alone for absolute
output. The [split VDP calls](docs/vdp.md#externally-synchronized-mode-transitions)
require external completion. Drain measured GP first; after a terminal
fault call split leave once and preserve the error. Existing bundled mode
calls still drain automatically.

An isolated agonvec 0.1.7 pin check in AGONOIDS kept `text_resident`, one encoder,
one `resident_io.o` and bundled mode calls. Both binaries grew by 62 B
over 0.1.6. W1 with sound matched all states, MOS packets, measured
instructions, model cycles and peak stack. The four font banks took
83,228 fewer instructions to prepare.

## Module notes and focused checks

[Numbered CSV](docs/csv.md) supports AGONRUNTIME-ADDON 0.1.2 and 0.1.5.
Both games use the optional Development [schema-2 exporter](docs/benchmark-csv.md).
Keep the run and request snapshots alive through export; sample metadata
at startup, write after the last measurement. The isolated checks in
[BUILD.md](BUILD.md#benchmark-csv-checks) include generated metadata,
arithmetic at two optimization levels and a disposable FAT image.

AGONOIDS selects the independent [two-word `rng`](docs/rng.md#two-words-rng).
Seed each caller-owned stream, including when the seed is zero.
`rng23` checks the same vectors on host and ADL.

[Automatic audio](docs/audio.md) needs only `vdp`. Reserve distinct physical
channels, use plan indices for live commands, and configure envelopes
before playback. Flush at event boundaries even without rendering.
Release the confirmed prefix on partial failure. Command 9 idles a
Console-8 voice; ENABLE is not an ownership probe. `audio22` uses
simulated audio replies and real GP. For the pending listening check,
`make audiotest` builds `build/adl/release/audiotest.bin` for channels
4…8. Try C, F, V, 9 and M; Esc silences the channels and returns to MOS.

[Text fields and score pages](docs/text-fields.md): `text_fields` is
direct by default. Select `text_resident` for optional digit, core or
complete banks and use the manifest flags in every translation unit.
Prepare each height and aspect once. `scores_view` borrows the table
and fields of heights 32 and 12. One layout serves direct and resident
output. Keep unchanged spans and page policy in the game. `text21`
compares expanded commands with direct geometry under RUNBIN. For the
pending graphical check run `make texttest`, then `RUNBIN texttest.bin`:
1 compares text, 2/3 compare score pages, 4 shows the editor, A changes
aspect and Esc releases both banks.

[Resident lists](docs/resident.md): plan disjoint banks, fill in ascending
order on the hidden mode 129 page and clear after the literal probes.
Only a complete bank with successful GP is callable. Both CALL and
MOVE/CALL invalidate the writer's pen. Release views before sources by
releasing the whole bank, also after partial setup. `res20` uses simulated
buffers and real GP. Run `make residenttest` for the pending graphical
check of pixel colour, swaps, repeated calls, trails and Esc cleanup.

Since 0.1.6, select `resident_group` for
[externally fenced groups](docs/resident.md#externally-fenced-groups).
Plan lower, immutable source ranges and separate replaceable slots.
Complete measured GP before group I/O. The caller owns
the shared setup and release fences; use `res28` for scripted packet,
ownership and failure checks. Emergency CLEAR is terminal and group-only.
The manifest includes `resident_io.c` once for either or both selections.
Keep `resident` for automatic GP banks. Update manual source and provenance
lists for the shared source and `src/resident_internal.h`.

[VDP transport](docs/vdp.md): one stream owner, one pending GP. Send
1…65,535 bytes directly, then reuse the CPU buffer. Drain before external
output and at boundaries even without a send. GP and point waits have
both tick and iteration limits; MOS UART writes themselves can block.
Stop on mismatch or timeout. Leave attempts mode 0 and cursor on without
clearing the fault. `vdp19` checks live GP wrap and the missing point reply
under Fab CLI. Verify real drawing fences and mode transitions separately.

Since 0.1.5, [measured fences](docs/vdp.md#optional-measured-fences)
use the same 8-byte ADL transport. Keep `av_vdp_fence.start` across
`av_vdp_request_measured` and `av_vdp_drain_measured`. Use `av_vdp_now`
for coherent U32 timestamps. Pass the gate for asynchronous completion
or NULL for synchronous reception. Only READY and BLOCKED confirm a GP;
IDLE does not. Drain before automatic output. The measured pixel call
uses a separate optional flush and preserves unrelated flags. Both pixel
APIs latch a timeout on a missing reply. Ordinary calls retain their
24-bit timing and packet boundaries. Budget 689 more code bytes in
`vdp.o` and check `__lsub` and `__lcmpu` in reduced runtimes.
AGONZONE uses measured fences for confirmed frames. Keep those timings
separate from submission-based measurements.

[Initials editor](docs/scoreedit.md): seed `scoreedit` with the held mask,
ASCII key and current tick. Poll once per sample. Only the finishing update
returns true; distinguish confirmation from timeout via `status`. Insert
the three bytes and save in the game. `scoreedit_view` appends the page
in the current colour; 4,542 B free is sufficient. `edit18` exercises both
aspects, rollback, repeat, key gating and the 15-second deadline under MOS.

17a: `make inputtest` builds the [interactive diagnostic](docs/input.md#interactive-test)
at `build/adl/release/inputtest.bin`. Run it on hardware or in the graphical
emulator to check port order, diagonals, both fire buttons and release.
R restarts detection; Esc returns to MOS.

[Input](docs/input.md): keep the three source masks separate until the
game chooses a merge policy. Accumulate edges on every poll and consume
only after delivery. Use the same tick sample for optional repeat; 36/10
ticks match the games' 18/5 steps. `input_auto` and `input_cli` are
independent additions. Pass the benchmark flag to detection at startup.
`input17` checks all 4,096 port combinations. Fab CLI returned all GPIO
bits low, so physical release needs a separate check. The addon supplies
`mos_getkbmap` for caching the bitmap pointer since 0.1.3.

[Timing](docs/clock.md): sample `av_mos_now()` once and reuse the low
24-bit tick value. MOS advances by two per VBlank; 120 ticks/s is nominal
at 60 Hz. Interval 2 and limit 8 match both games. Keep rendering
policy in the game. Use independent `stats` for elapsed-window rates;
do not replace confirmed-session bins with submission counts. `clock16`
checks synthetic samples and live MOS progression. Benchmark step budgets
remain independent of elapsed time.

[scorestore](docs/scorestore.md) loads primary, backup, then temporary
without changing files. A save rechecks all copies, protects a sole valid
temporary file, verifies the new bytes and rotates. Only `AV_SCORESTORE_OK`
means saved; preserve unsaved RAM scores on failure. Select the module via
the manifest to enable codec inspection. `store15` uses a disposable Fab SD
and checks the resulting files. The addon supplies the required MOS 3
FatFS wrappers since 0.1.4.

[scorecodec](docs/scorecodec.md) reads both legacy formats and writes only
`AGONVEC-HIGHSCORES-1`. Supply the exact game ID and a complete, immutable
file span. Decode preserves the table on failure. `codec14` checks both
imports and exact output via RUNBIN. For ten places and an eight-byte ID,
allow 188 bytes of input and 187 of output. Check EOF separately: a shorter
AGONOIDS file ending at a row boundary can still be valid. Migrate only at
the next regular save and preserve a known good copy.

The independent [scores](docs/scores.md) module ranks positive `uint32_t`
scores in caller storage. Keep equal scores in arrival order. Initials are
exactly three bytes without a terminator; three spaces are valid. Use only
the occupied prefix. Insertion checks rank again. `scores13` verifies the
complete top ten, including high-bit values and storage guards via RUNBIN.

Select [text](docs/text.md) for direct, bounded glyph and line output.
It adds `display`, `font` and `plot`. Prepare each used height and aspect
once. Keep the separate rounding of cell origin and local X, and the
bottom-right pen after a filled dot. A rejected call preserves the list
and pen; unused bytes may change. `text12` checks both aspects via RUNBIN.

The optional [font](docs/font.md) supplies 48 constant paths and reusable
metrics for heights 6…72. `font11` checks representative events and metrics
via RUNBIN; host tests compare every path. Preserve the consumer's choice
of missing glyph, size fallback and odd-width centering. Use one cursor per
traversal. The host text check shares the original ASCII reference paths.
The SDK and addon 0.1.5 supply `__bdivu` for size setup.

Initialize [display](docs/display.md) once per layout. Keep raster anchors
fixed and round each logical X offset from the same origin. `display10`
checks both aspects and, when `plot` is selected, the resulting command bytes.

The optional [PLOT writer](docs/plot.md) builds complete command groups
in caller storage. `plot09` checks bytes and state via RUNBIN. Keep its
relative overflow cases when changing coordinate types: native ADL `int`
sums passed where a 16-bit variant failed in the ADL emulator.

Development builds may select `benchmark` for [profiles and fixed-step runs](docs/benchmark.md).
The consumer owns the profiles. Parse, resolve the request, then pass a
non-null config profile for reference runs. For step-based profiles, include
`benchmark_run.h`, check before each update and count only completed updates.
Keep the controller across game restarts. `bench06` checks profile selection;
`bench07` checks transitions and counter boundaries via MOS. The consumer
owns the loop and decides which events to time and report.

`cli` uses the independently selectable `decimal` module. See
[CLI integration](docs/cli.md) for per-game option lists, startup order and
extension handlers. The `cli05` ADL test uses the real MOS argument vector.

The `config` module provides a [startup resolver](docs/config.md) with
injected reads and native tests. No companion libraries are required. The ADL
smoke link is a test harness, not a runtime choice for consumers.

`mos_env` provides the optional MOS 3.0+ reader. Its private lookup bridge
is isolated for later runtime integration. See [design commitments](docs/architecture.md)
and [build instructions](BUILD.md) for the `env04.bin` target check.
