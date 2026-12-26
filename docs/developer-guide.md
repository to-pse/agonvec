# AGONVEC Architecture & Developer Guide

**C programming for vector games on Agon computers**

**Tobias Erichsen** · December 2026

From a first PLOT list to a double-buffered game loop, a 3D wireframe renderer and a MOSlet that launches both reference games.

**Reference edition** · AGONVEC 0.1.11 · agondev 0.23 · MOS 3.0.2 · eZ80 ADL

<!-- page -->

## 1. Introduction

An Agon game runs on two processors with different jobs. The eZ80 decides where a ship is, whether a shot hit it and what to draw next. The video display processor (VDP) executes drawing and audio commands. Between them is a byte stream. An edge that takes one line of C to describe can cost two commands to transmit, and sending the last byte does not mean the player has seen the result.

Select AGONVEC's C and assembly modules at build time. Your program controls buffer size, simulation, submission and recovery if the VDP stops answering. A line drawing program need not link a score editor, an audio manager or a 3D library.

### Three ways to read this guide

| Start with | What to follow through the code |
|---|---|
| **First program** · chapters 2–5 | Build an ordinary ADL binary, draw a triangle and return to MOS. Learn when a list can be reused. |
| **Game loop** · chapters 6–11 | Turn a button into a simulation event, render independently of time steps, save a score and measure a run. |
| **Applications** · chapters 12–15 | Trace a complete launch and return, compare two game architectures and prepare your own release. |

### Reference environment

The reference setup is a Heber Agon Console8 with MOS 3.0.2 and VDP 2.16.0, as documented by AGONZONE. Graphics use double-buffered 640 × 480 with four colours. Check buffered commands, General Poll and point replies on your firmware. A simulated command-line VDP cannot demonstrate display quality or audio.

### Project directory

| Project | GitHub repository | Role |
|---|---|---|
| AGONVEC 0.1.11 | <https://github.com/to-pse/agonvec> | Vector game modules |
| AGONRUNTIME-ADDON 0.1.5 | <https://github.com/to-pse/agonruntime-addon> | Heap-free runtime |
| EZ80MATH 0.1.10 | <https://github.com/to-pse/ez80math> | Fixed-point arithmetic |
| AGONSELECT 0.1.0 | <https://github.com/to-pse/agonselect> | 2D and 3D launcher |
| AGONOIDS 0.3.0 | <https://github.com/to-pse/agonoids> | Wrapping 2D playfield |
| AGONZONE 0.3.0 | <https://github.com/to-pse/agonzone> | 3D wireframe combat |

> **Scope.** Your application owns the scene, physics and loop. See the [public headers](../include/agonvec/) for interfaces and the module guides for limits and failure cases.

<!-- page -->

## 2. Architecture

### What goes into a BIN?

![Build host, ADL application, selected modules, runtime, MOS and VDP](diagrams/architecture.svg)

*Figure 1. The build host produces a single program. The runtime supplies services to the linked code; MOS and the VDP are already on the machine.*

The application owns the loop and all long-lived state. It can call the runtime directly, for example to run a MOS command. AGONVEC neither starts the program nor dynamically loads modules. A pure geometry operation can run on a host without MOS; a transport operation needs target services.

| Component | When you need it |
|---|---|
| **agondev 0.23** | The reference ADL builds use its compiler, assembler, linker, naming tool and Make integration. |
| **AGONVEC 0.1.11** | Compile the selected modules and their dependencies. `plot` alone builds bytes in RAM; add `vdp` to submit them through AGONVEC. |
| **Runtime** | Chapter 3 uses the SDK runtime. All three applications build a private **AGONRUNTIME-ADDON 0.1.5** instead: heap-free startup, static exit handling and a subset of libc, MOS and compiler helpers. |
| **EZ80MATH 0.1.10** | AGONSELECT and optimized AGONZONE link this archive. AGONOIDS and the triangle do not. |

The add-on does not supply every SDK function. For example, AGONSELECT extracts `mos_oscli.o` from the SDK archive for its launch call. Check the link map for the actual providers. Avoid linking two startup implementations together.

See the [architecture notes](architecture.md) and [consumer build contract](../BUILD.md#consumer-makefile) for dependency and ownership rules.

<!-- page -->

## 3. Getting started

### Prepare a sibling workspace

Use a Linux shell, GNU Make, standard Unix tools and Python 3 for library tooling and Development metadata. Put the `bin/` of the unpacked [agondev 0.23 SDK](https://github.com/AgonPlatform/agondev/releases/tag/v0.23) first on `PATH`. Keep its directory structure intact. Check `agondev-config --prefix` and `agondev-config --makefile`; the helper's own version does not identify the SDK release.

Unpack the complete source trees into one parent directory. Use these names; the default paths are relative to each application. The IDs below pin the library inputs for the reference applications. For a checkout, compare `git rev-parse HEAD` and check for local changes. For an archive, verify its published checksum.

```text
agonvec/            0.1.11  ab162d8daf3f5a352b2d13fb5aa0f38930044632
agonruntime-addon/  0.1.5   71159035580185212f9bd44f477ffda9bfe3a6d6
ez80math/           0.1.10  0b5a790d9ee4077db13ba55d2b5c77424df8803f
agonoids/           0.3.0
agonzone/           0.3.0
agonselect/         0.1.0
triangle/                   your program
```

### Build from the parent directory

```sh
make -C agonvec AGONVEC_MODULES="plot vdp" test adl
make -C agonruntime-addon runtime
make -C ez80math lib
make -C agonoids
make -C agonzone
make -C agonselect
mkdir -p triangle/src
```

The first line needs a host C11 compiler and assumes the [AGONVEC build](../BUILD.md) SDK location; override `ADL_PREFIX` with the SDK prefix if necessary. It runs host checks and cross-builds target checks. The first two lines are useful checks, not installation steps: applications compile AGONVEC sources and build their own add-on. Build `lib/libez80math.a` before the selector; optimized AGONZONE invokes the library build itself.

For other layouts, pass `AGONVEC_DIR`, `AGONRUNTIME_ADDON_DIR` and, where used, `EZ80MATH_DIR` as absolute paths. Clean or start fresh after changing versions. A version check cannot detect different source trees carrying the same version.

### Install an ordinary game

Copy the named BIN from the application's `bin/` directory to the SD root. For example, type `RUNBIN /agonoids.bin` at the MOS prompt. Skip `.noname.bin`, an intermediate file. AGONSELECT needs a different installation location (chapter 12).

<!-- page -->

### First program: a triangle

Save this as **`triangle/src/main.c`**. The first four bytes clear the graphics area and select logical colour 3. One MOVE and three DRAWs close the triangle. Prepare the list before taking over the screen.

```c
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agon/mos.h>
#include <agonvec/plot.h>
#include <agonvec/vdp.h>

int main(void)
{
    static const uint8_t setup[] = {16, 18, 0, 3};
    uint8_t bytes[24];
    av_plot_writer w;
    av_vdp v;
    if (!av_plot_init(&w, bytes, sizeof bytes) ||
        !av_plot_absolute(&w, AV_PLOT_MOVE, 320, 140) ||
        !av_plot_absolute(&w, AV_PLOT_DRAW, 440, 340) ||
        !av_plot_relative(&w, AV_PLOT_DRAW, -240, 0) ||
        !av_plot_absolute(&w, AV_PLOT_DRAW, 320, 140))
        return 1;

    av_vdp_init(&v);
    bool ok = av_vdp_enter(&v) &&
              av_vdp_send(&v, setup, sizeof setup) &&
              av_vdp_send(&v, w.data, av_plot_size(&w)) &&
              av_vdp_send(&v, av_vdp_swap, sizeof av_vdp_swap) &&
              av_vdp_pixel(&v, true);
    if (ok) (void)getch();
    return av_vdp_leave(&v) && ok ? 0 : 1;
}
```

**`triangle/Makefile`** · Use literal tabs for the two recipe lines. This small rule handles a C-only selection; use the assembly rule in `agonselect/Makefile` as well when adding `input` or `mos_env`.

```make
# SPDX-License-Identifier: GPL-3.0-or-later
NAME := triangle
AGONVEC_DIR ?= ../agonvec
AGONVEC_MODULES := plot vdp
include $(AGONVEC_DIR)/mk/agonvec.mk
include $(shell agondev-config --makefile)
CFLAGS += $(AGONVEC_CPPFLAGS) -Wall -Wextra
AV := $(patsubst $(AGONVEC_ROOT)/src/%.c,obj/av/%.o,$(AGONVEC_SOURCES))
OBJS += $(AV)
$(LINKBINARY): $(AV)
$(AV): obj/av/%.o: $(AGONVEC_ROOT)/src/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@
```

Run `make -C triangle`. Copy `triangle/bin/triangle.bin` to the SD root, enter `RUNBIN /triangle.bin` and press a character key to leave. If it returns immediately, check support for the point reply. Use a clean build after changing headers or the module list.

<!-- page -->

## 4. Application lifecycle

![Startup, resource preparation, sampling, fixed updates, optional rendering and cleanup](diagrams/lifecycle.svg)

*Figure 2. Simulation can advance several times per drawing pass. Route setup failures to the same cleanup path, releasing only resources acquired so far.*

### Enter once

Runtime startup initializes the C environment and MOS system-variable pointer. Parse options before changing mode. Initialize one `av_vdp` on a quiet channel. `av_vdp_enter` selects mode 129, pixel coordinates and cursor off. Set colours, upload lists and configure sound before starting the clock.

### Give the loop a policy

Include `<agonvec/mos_clock.h>` and `<agonvec/mos_input.h>`. In this play-loop fragment, your `draw_frame` submits and synchronizes; `step` and `finished` implement game rules.

```c
const volatile uint8_t *map = av_mos_input_init();
av_input_edges e = {0};
av_clock sim;
if (!av_clock_init(&sim, av_mos_now(), 2, 8)) return false;
while (!finished()) {
    av_input_sample s;
    av_mos_input_read(&s, map);
    av_input_update(&e, av_input_merge(&s, AV_JOY_BOTH));
    uint8_t n = av_clock_advance(&sim, av_mos_now());
    if (!n) continue;
    for (uint8_t i = 0; i < n && !finished(); ++i) {
        step(e.held, e.pressed);
        av_input_consume(&e);
    }
    if (!finished() && !draw_frame()) return false;
}
```

### Leave once

Drain requests, silence owned channels and fence drawing before freeing geometry. Check cleanup results. Even after a fault, call `av_vdp_leave` once. It attempts mode 0 and cursor on rather than restoring an arbitrary previous mode. Report errors after leaving graphics.

<!-- page -->

## 5. Vector graphics

### From a model to pixels

Keep world coordinates, local model offsets and raster positions separate. The reference raster runs from `(0,0)` at top left to `(639,479)` at bottom right. Positive Y points down. Its centre anchor is `(320,240)`. The exclusive end anchor `(640,480)` lies outside the visible pixels.

Pick `AV_ASPECT_4_3` for an unstretched image, even on a widescreen monitor with side bars. Use `AV_ASPECT_16_9` when the monitor stretches the whole raster. Neither setting changes the mode. Correct local horizontal distances by ¾ in the latter case, rounding to nearest with ties away from zero. Keep the object's raster origin fixed.

| A square centred at (320,240) | Left / right X | Top / bottom Y |
|---|---|---|
| Local offsets ±64, 4:3 | 256 / 384 | 176 / 304 |
| Same offsets, stretched 16:9 | 272 / 368 | 176 / 304 |

The second square occupies fewer raster columns but regains its proportions on the stretched display. For relative paths, compute each corrected point from the same origin **before** subtracting successive positions. Adding rounded strides accumulates error.

```c
#include <agonvec/display.h>
#include <agonvec/plot.h>

bool roof(av_plot_writer *w, const av_display *d)
{
    int left = av_display_x(d, 320, -64);
    int right = av_display_x(d, 320, 64);
    return av_plot_absolute(w, AV_PLOT_MOVE, left, 240) &&
           av_plot_absolute(w, AV_PLOT_DRAW, 320, 176) &&
           av_plot_absolute(w, AV_PLOT_DRAW, right, 240);
}
```

Initialize the caller's profile with `av_display_init(&d, aspect)`. The [display helpers](display.md) do not clip. Validate both absolute coordinates and relative deltas against **−32768…32767** before calling the writer.

### Pen state and list capacity

Each PLOT costs six bytes: opcode 25, mode and two little-endian 16-bit components. Absolute MOVE/DRAW use modes 4/5; relative MOVE/DRAW use 0/1. `av_plot_line` omits a redundant MOVE. `AV_PLOT_DIRECTED` ends at B; `AV_PLOT_REVERSIBLE` may finish at A if starting at B saves a MOVE. Use the latter for independent wireframe edges.

On insufficient space the [writer](plot.md) leaves that operation unapplied. Submit the preceding bytes and call `av_plot_reuse` only if the predicted pen remains valid. Retry the rejected operation once space is available. If even an empty list is too small, change the buffer or the operation. Use `av_plot_reset` for a new frame.

<!-- page -->

### Text, buffers and reusable geometry

The [vector font](font.md) describes strokes on a 4 × 6 unit grid. Its 48 entries include uppercase letters, digits, space and selected punctuation. Prepare a size for the current aspect and height (6…72). For a centred title, pass an explicit byte count excluding the string terminator:

```c
#include <agonvec/text.h>

bool title(av_plot_writer *w, const av_display *d)
{
    av_text_size size;
    const av_text_layout at = {
        320, 60, 0, AV_ANCHOR_CENTER, AV_ANCHOR_CENTER,
        AV_TEXT_QUESTION
    };
    return av_text_prepare(&size, d, 32) &&
           av_text_write(w, &size, &at, "READY", 5) == AV_TEXT_OK;
}
```

For repeated drawing cache the prepared size. [Direct text](text.md) appends absolute strokes; `text_relative` can encode a reusable program without managing VDP IDs. `text_fields` handles formatted fields. `text_resident` adds a glyph bank. The application still chooses colour and sends the list.

### Decide what crosses the wire

| Strategy | Good fit | Cost or constraint |
|---|---|---|
| Direct PLOT | First renderer, changing topology, clipped edges | Transmit each command each frame. Simple to inspect and compare. |
| Resident bank | Repeated glyphs and local outlines | Upload first; position and CALL later. Reserve IDs and track pen changes. |
| Resident group | Related views over shared point data | Update vertices while reusing command prefixes. The caller manages fences and release order. |

Use [checked claims](resident.md) on a hidden page and clear probe marks. Exclusive setup overwrites IDs and requires prior ownership. Never use ID 65535 for an ordinary buffer: CLEAR there clears all buffers. A six-byte CALL reduces transmission only when it replaces enough other work to repay setup, placement and updates. The VDP still executes the strokes.

### Present a frame

Draw to the hidden page, send `av_vdp_swap` and account for completion. Redraw both pages before relying on static content. `av_vdp_send` accepts 1…65,535 bytes per call; skip empty lists. Once it returns successfully the CPU buffer can be reused. Resident storage has a longer lifetime.

`av_vdp_request` followed by `av_vdp_drain` checks command progress by General Poll (GP). `av_vdp_pixel(&v, true)` requests a drawing flush and waits for a point reply. Neither measures physical scanout. On timeout or mismatch stop normal output; see the [transport failure contract](vdp.md).

<!-- page -->

## 6. Input handling

### Preserve the source until you know the action

`av_mos_input_init()` sets up the joystick pins and returns a live keyboard bitmap. Keep it as `const volatile uint8_t *`. Each `av_mos_input_read(&sample, map)` reads both ports and the relevant keyboard rows. These separate reads are not an atomic snapshot. The library converts active-low GPIO bits into active-high masks.

| Source in `av_input_sample` | Meaning |
|---|---|
| `keys` | Cursor directions and Space as Fire 1. Read extra keys separately. |
| `joy1`, `joy2` | Independent direction and Fire 1 / Fire 2 bits on each physical port. |
| Combined | `av_input_union` retains opposites; `av_input_merge` cancels them by axis. Both include the keyboard. |

Choose `AV_JOY_1`, `AV_JOY_2`, `AV_JOY_BOTH` or `AV_JOY_NONE`. For a two-player game read each port independently; two calls to the merge helper would give both players the keyboard. Use the [input diagnostics](input.md) to check the wiring before debugging actions.

### Levels, edges and release gates

Hold thrust while a level is set. Trigger a jump once on a press. Zero-initialize `av_input_edges` and call `av_input_update` on each sample. Until `av_input_consume`, a sampled tap can set both `pressed` and `released`; repeated changes coalesce. A tap entirely between samples is invisible. In chapter 4 only the first catch-up step sees the press.

For a menu transition, initialize a byte `blocked` to the held buttons. `av_input_gate(&blocked, held)` masks each until it has been released. Track edges per source before merging when the first button chooses a port. Use `av_input_repeat_poll` for repeats rather than counting rendered frames.

### AGONOIDS: one jump action, three ways to request it

1. Fire 1 selects the starting joystick; port 1 wins simultaneous starts. Space retains the current port, initially 1. Gate the starting input until release.
2. During play, take only the chosen joystick. If `--no-hyperspace-down` is active, remove its Down bit **before** mapping Fire 2 to Down. Merge the keyboard afterwards.
3. Test the combined action for a fresh press and an expired cooldown. A one-button stick can pull back; a two-button stick can use Fire 2. The keyboard Down arrow remains available. `--no-hyperspace` disables the action itself.

The mapping applies only to play. Down still edits initials, and Fire 2 does not confirm them in this game. The optional `input_cli` and `input_auto` modules provide option parsing and interactive detection for applications that choose them. They do not assign game actions.

<!-- page -->

## 7. Timing and game architecture

### Define the unit of time

MOS 3.0.2 adds **two** to the time counter per VBlank. At 60 Hz that is nominally 120 ticks per second, observed in pairs. At 50 Hz it is 100. A two-tick step therefore follows the signal rate. A target of 60 steps per second is a timing assumption, not a measured frame rate.

`av_mos_now()` samples the low 24 bits. Use `av_elapsed(now, start)` across wrap only for intervals shorter than one revolution (16,777,216 ticks). Sample once and pass the result down. The [clock module](clock.md) schedules updates; it never waits for a display.

| New ticks, starting at phase zero | Step interval 2, limit 8 | What the renderer sees |
|---|---|---|
| 0 | No step | Keep pending input; an overlay can still redraw. |
| 6 | Three steps | One frame can show the third state. |
| 22 | Eight steps, `limited` set | Three excess whole steps discarded. |

`av_clock_advance` keeps fractional phase. `av_clock_pause` and `av_clock_resume` exclude the pause; `av_clock_reset` discards phase. Count steps and frames separately. A backlog limit bounds work after a stall at the cost of simulated time.

### Make a replay independent of drawing

Update positions, collisions, AI and cooldowns in a fixed order. Record **per-step** input rather than one sample per rendered frame. Include the starting options, seed and stream state in a replay contract. A deterministic seed cannot compensate for a change in draw order from the random generator.

- **AGONOIDS:** seed an `av_rng` with `av_rng_seed`. `av_rng_bounded(&rng, 360)` gives 0…359 using one draw. Keep the title animation's stream separate. `--seed=123` restarts gameplay from the same seed.
- **AGONZONE:** `av_rng16_next(&state)` advances a single `uint16_t` in place. Zero stays zero. The game derives separate words for terrain, decisions and effects. Adding a volcano spark need not change an opponent's next move.

### Put transitions in one place

AGONOIDS cycles from title (10 nominal seconds) to scores (10) to a silent automated demo (up to 30). Starting from the demo must restore the player's settings and random stream. A demo never submits a highscore. Leaving gameplay should also stop sustained thrust and UFO sounds.

Model these as state entry and exit actions. Keep attract duration, score eligibility and controller changes in the game. The [random generators](rng.md), clock and input masks have no knowledge of those rules.

<!-- page -->

## 8. Audio

### Treat sound as another producer on the VDP stream

Select `audio` for automatic setup replies and flushing, or `audio_external` when the game schedules every send and fence. Bind one audio owner to the same `av_vdp` used for drawing. Reserve distinct physical channels in 0…31; enabling an already enabled channel does not prove that it is free.

The following fragments use the automatic API. Call `open_sound` once with an initialized transport. Call `hit_sound` on a collision. Check `close_sound` on shutdown, including after failed setup. The static objects keep the plan and wire storage alive throughout.

```c
#include <agonvec/audio.h>

static av_audio sound;
static av_audio_voice voice[] = {
    {.channel = 4, .wave = AV_AUDIO_NOISE}
};
static uint8_t wire[32];

bool open_sound(av_vdp *v)
{
    return av_audio_init(&sound, v, voice, 1, wire, sizeof wire);
}

bool hit_sound(void)
{
    return av_audio_play(&sound, 0, 28, 0, 100) &&
           av_audio_flush(&sound);
}

bool close_sound(void)
{
    return av_audio_release(&sound);
}
```

The call plays **slot 0**, mapped here to **channel 4**, at level 28 for 100 ms. Simple noise ignores frequency. For a pitched generator supply hertz. The VDP runs timed notes and envelopes. A new play on the same slot can interrupt a previous effect. For a continuous motor use `AV_AUDIO_FOREVER`, update frequency or volume as needed and stop it explicitly.

### Two scheduling choices

**AGONOIDS** uses channels 0–9. `src/sound.c` maps shots, impacts, thrust and a background pulse to slots. It configures envelopes, changes the pitch of active effects and flushes commands from the loop. `--no-sound` avoids taking the channels.

**AGONZONE** batches events in a 144-byte buffer. `src/sound.inc` controls priorities and retriggers, then calls `av_audio_external_send` after geometry. Finish a measured GP before competing I/O. External scheduling makes buffer capacity and synchronization the application's responsibility.

For packet limits, release behaviour and Development-only status probes, see [VDP audio](audio.md). Listen on the intended output: accepted packets alone cannot establish levels, timing or balance.

<!-- page -->

## 9. Mathematics and 3D rendering

### Choose the representation first

EZ80MATH supplies bounded integer operations for ADL. It does not own a camera, tables or geometry. Build `make -C ez80math lib` from the workspace parent, include `<ez80math.h>` from `ez80math/public/` and link `lib/libez80math.a` **after** calling objects. The separate `include/` tree contains test interfaces.

In Q14, 1.0 is 16,384 and −0.5 is −8,192. An `int16_t` coefficient represents −2 through just under +2. Multiplying an integer distance by a Q14 sine gives a scaled numerator; divide once by 16,384 to recover integer distance. Signed division here truncates towards zero. An arithmetic right shift of a negative product can round differently.

| Public operation | Intended use |
|---|---|
| `ezm_mul16` | Exact signed 16 × 16 product in `int32_t`. |
| `ezm_q14` | Divide a signed 32-bit numerator by 16,384. |
| `ezm_mul_q14` | Multiply two signed 16-bit values and scale once. |
| `ezm_madd_q14`, `ezm_msub_q14` | Form two products, add or subtract, then scale once. |
| `ezm_project`, `ezm_project_signed12` | Divide a scaled magnitude or a bounded signed component by depth. |

### Rotate a camera-relative point

For an XZ pair already in signed 16-bit range and Q14 sine and cosine, the camera yaw convention used in AGONZONE can be expressed as follows. Keep the result wide until the next stage has established its bounds.

```c
#include <ez80math.h>

void yaw(int16_t x, int16_t z, int16_t s, int16_t c,
         int32_t *side, int32_t *depth)
{
    *side  = ezm_msub_q14(x, c, z, s);
    *depth = ezm_madd_q14(x, s, z, c);
}
```

With `s = 0` and `c = 16384` this is the identity. With `s = 16384` and `c = 0` the result is `(−z,x)`. These two tests catch swapped signs without needing a display.

For a mesh, AGONZONE retains raw scaled centres and offsets until they have been added. Rounding them independently can move a shared corner by a pixel. Its world and camera components are bounded to −8192…8192; differences can reach 16,384. Re-establish the intermediate bounds before increasing world size.

<!-- page -->

### Perspective, clipping and Signed12

![Plan view: x 96 at depth 512 projects to 48 pixels at focal length 256](diagrams/projection.svg)

*Figure 3. Similar triangles give offset = focal length × component / depth. The near plane protects the division; it is not the image plane.*

In AGONZONE, camera X points right, Y up and Z forward. Reject edges wholly behind `z = 16`. For a crossing, interpolate the cut in camera space before projecting either visible endpoint. Clip the result again to the viewport before packing PLOT coordinates.

```text
screen_x = 320 + trunc(fx * x / z)    fx = 256 (4:3) or 192 (16:9)
screen_y = 240 - trunc(256 * y / z)
```

For `(96,32,512)`, the result is `(368,224)` at 4:3 or `(356,224)` at 16:9. Compute the wide correction inside the division. Passing `3*x` and `4*z` to a 256-based divider gives the same ratio, provided **the transformed arguments** fit. Do not correct the projected X a second time.

| Route | Check before narrowing or calling |
|---|---|
| `int ezm_project_signed12(int v, unsigned int z)` | −1023 ≤ v ≤ 1023 and 128 ≤ z ≤ 0xFFFFFF. Returns `trunc(256*v/z)`. |
| `uint32_t ezm_project(uint16_t magnitude, uint32_t z)` | Magnitude ≤ 65,535 and 16 ≤ z ≤ 0xFFFFFF. Restore sign in the caller. |
| Wider caller calculation | Use sufficiently wide products and division for other supported points. Never divide by zero. |

**Signed12 describes the division path**, not a general signed 12-bit input type. Neither routine checks its bounds. A visible point at depth 127 still needs another route. Test both signs at 1023/1024 and depths 15/16 and 127/128.

AGONSELECT instead constrains its tank pose and camera distance so both projected components always qualify. That makes a small preview considerably simpler than a freely moving camera. See `agonzone/docs/PROJECTION.md` for the general case.

<!-- page -->

## 10. Configuration and persistent data

### Parse first, resolve second

Select `cli config mos_env` for a normal interactive application. `cli` adds the bounded decimal parser. Supply only the options you support in a null-terminated list. The [parser](cli.md) reads from `argv[1]`, matches entire names and stops on the first error, help or version request. Values follow `=` in the same argument. The last valid repeated value wins.

```c
#include <stddef.h>
#include <agonvec/cli.h>
#include <agonvec/mos_env.h>

int settings(int argc, char **argv, av_config *cfg)
{
    static const av_cli_option *const options[] = {
        &av_cli_aspect, &av_cli_help, NULL
    };
    av_cli_args args;
    av_cli_status rc = av_cli_parse(&args, argc, argv, options, NULL);
    if (rc == AV_CLI_HELP) return 1;   /* Caller prints usage. */
    if (rc != AV_CLI_OK) return -1;    /* Inspect args.error_index. */
    return av_config_resolve(cfg, &args.config, NULL,
                             av_mos_env_read, NULL) == AV_CONFIG_OK
           ? 0 : -1;
}
```

Only read `cfg->aspect.value` after a zero result from this application helper. With no profile, precedence is **explicit CLI → MOS environment → built-in default**. An explicit `--aspect=4:3` is different from omitting the option. Invalid CLI text fails parsing. A missing, invalid or unreadable environment value falls back to the default. Inspect `aspect.origin` to explain the choice.

### Try the precedence at the MOS prompt

```text
SET AgonVec$Aspect 16:9
RUNBIN /agonoids.bin
RUNBIN /agonoids.bin --aspect=4:3
UNSET AgonVec$Aspect
```

The first launch compensates for stretch; the second uses uncorrected 4:3 raster geometry. Neither changes how the monitor displays the raster. The environment is shared across launches. A selector's command-line option affects the selector alone. To persist a `SET` across boots, include it in the active SD startup script.

### Isolate a benchmark

A non-null `av_config_profile` skips the environment aspect read. An unlocked profile accepts CLI or default; a locked aspect rejects conflicting CLI values. Platform and host fields describe a run rather than changing the simulation. `AgonVec$HyperspaceDown` is AGONOIDS policy, outside the shared [configuration resolver](config.md).

<!-- page -->

### Highscores: ranking, editing and storage

The game decides whether a run qualifies. Check eligibility before opening an editor. A playable demo can exercise the entire simulation without changing anyone's score file.

| Stage | Responsibility |
|---|---|
| [scores](scores.md) | Initialize caller-owned rows. Rank positive 32-bit scores in descending order, after existing ties. Negative rank means no insertion. |
| [scoreedit](scoreedit.md) | Feed levels, time and the ASCII key or zero. Start with the held entry sample so the starting press cannot confirm a letter. Inspect confirmed versus timeout status. |
| [scorecodec](scorecodec.md) | Encode the game ID and rows, validate input, accept supported legacy formats. No file I/O. |
| [scorestore](scorestore.md) | Read and rotate three distinct paths on one volume using MOS FatFS. No screen or keyboard dependency. |

Use three **bytes** of initials, not a NUL-terminated string. `av_scoreedit_update` signals the result once. Decide how to handle timeout. Then call `av_scores_insert` and use its returned rank, since the current table determines the final position. A successful insertion changes RAM only.

### A recovery-aware load

```c
#include <agonvec/scorestore.h>

static av_score_entry rows[10];
static av_scores table;
static char scratch[AV_SCORECODEC_BUFFER_SIZE(10)];
static const av_scorestore files = {
    "ORBIT", "/orbit.hi", "/orbit.bak", "/orbit.tmp",
    scratch, sizeof scratch
};
static bool io_error;

av_scorestore_result first_load(void)
{
    if (!av_scores_init(&table, rows, 10))
        return AV_SCORESTORE_INVALID_TABLE;
    return av_scorestore_load_ex(&files, &table, NULL, &io_error);
}
```

Try primary, backup, temporary in order, stopping at the first valid copy. Missing primary plus valid backup and unreadable primary plus valid backup both return `AV_SCORESTORE_BACKUP`. Only the latter sets `io_error`. AGONZONE blocks saving after a read error even if recovery succeeded. AGONOIDS uses the simpler `av_scorestore_load`.

`av_scorestore_save(&files, &table)` checks existing copies, writes and verifies the temporary file, protects the previous valid copy and attempts installation. Only `AV_SCORESTORE_OK` confirms installation. Preserve the in-memory score on failure. Loading alone never migrates an old file; the next regular save can. Keep separate backups for older games.

<!-- page -->

## 11. Performance and memory

### Read the map, not just the file size

In the reference eZ80 ADL ABI, ordinary `int` and data pointers occupy three bytes. Use fixed-width types for file fields, packets and arithmetic that must be wider. Cast **before** multiplying when the intermediate could overflow. Passing host tests with a 32-bit `int` does not prove a 24-bit expression safe.

The ordinary program starts at `0x40000`. The SDK defaults reserve `0x70000` bytes, with `STACKTOP` at `0xB0000`. Runtime startup, code and constants come first. Initialized writable DATA occupies file and RAM space. BSS occupies RAM but needs no equivalent payload in the BIN. The stack grows down while the static image occupies the low end.

```sh
grep -E '^\.(text|data|bss) |bss_end =|STACKTOP =' bin/agonzone.map
```

### Worked examples from cross-links

The following are build outputs for the chapter 3 sources and default application options with agondev 0.23. Development examples use unpacked source snapshots. These are byte counts and addresses, **not measurements of stack use or speed**.

| Target | BIN bytes | BSS bytes | `bss_end` | Gap to `STACKTOP` |
|---|---:|---:|---|---:|
| AGONOIDS Release | 55,279 | 6,505 | `0x4F158` | 396,968 B |
| AGONOIDS Development | 80,081 | 6,561 | `0x55272` | 372,110 B |
| AGONZONE Release | 203,130 | 32,060 | `0x796B6` | 223,562 B |
| AGONZONE Development | 356,776 | 53,562 | `0xA42E2` | 48,414 B |

For example, `0xB0000 − 0xA42E2 = 48,414`. That space must accommodate the deepest call chain, saved registers, interrupt activity and any other runtime use. Inspect the map again after adding large arrays or diagnostics. The add-on avoids heap allocation; linker symbols naming heap bounds do not create an allocator.

### Choose what to optimize

AGONOIDS favours `-Oz` for game code. AGONZONE defaults to `-O2`. AGONSELECT uses `-Oz` to meet a tight MOSlet limit. Compare the same workload and map after a flag change. Check generated arithmetic helpers and code size as well as time. A faster inner loop may have little effect if the next frame waits for the VDP.

Start with bounded storage and explicit capacities. A larger PLOT buffer can reduce calls but cannot reduce the number of bytes in the same list. Reusing an endpoint or a resident program can.

<!-- page -->

### Measure a workload you can reproduce

Use the Development binaries in `bin-development/`. Copy the matching named files to a writable test SD root. Record the BIN hashes, build manifests, firmware, physical hardware or emulator version, host where relevant, display mode, aspect and full command. Set platform metadata truthfully; the following declaration is for a physical run.

```text
SET AgonVec$Platform hardware
RUNBIN /agonoids.bin --benchmark=w1 --aspect=4:3
RUNBIN /agonzone.bin --benchmark=quick --aspect=16:9
```

1. **Check the workload.** AGONOIDS W1 uses seed 123, 3,600 steps, FULL/FAST and no sound. The expected state hash `A8C05AB5` (`ao_fnv1a32_le915_v2`) comes from the previously tested 0.2.2 build, which is functionally equivalent for W1. It is not the result of a new 0.3.0 benchmark run. AGONZONE Quick needs sound enabled and should produce 16 rows ending with 3,600 PLAY steps, default seed 42.
2. **Check the run and the file separately.** Reject aborts, incomplete windows, failed fences and CSV errors. Find the printed path. Schema-2 names start at `/agonoids-bench-v2-000001.csv` or `/agonzone-bench-v2-000001.csv`. Keep the original file and metadata together.
3. **Repeat under the same conditions.** Change one variable. Compare state or geometry first, then frame counts, long intervals, bytes and waits. Keep physical and emulator series separate. Never count an unconfirmed frame as a confirmed one.

### Know what each number counts

| Evidence | Example | Interpretation |
|---|---|---|
| Physical Console8 | 1,418 frames in 7,210 ticks, 23.6 FPS120 | Historical AGONZONE Quick 16:9 PLAY, confirmed frames. |
| Emulator | 1,758 frames in 7,210 ticks, 29.3 FPS120 | Same historical workload, different execution platform. |
| Packet calculation | 11 + 4 × 8 + 6 = 49 bytes | A hybrid box update plus CALL, excluding setup. No timing implied. |

The measurements are from **0.2.0-signed12**, `agonzone/docs/PERFORMANCE.md`. The exports do not identify firmware or emulator versions. They are not 0.3.0 results. FPS120 is frames × 120 / elapsed ticks, not monitor refresh. AGONOIDS counts submissions rather than waiting for a GP each frame.

Use [benchmark runs](benchmark.md) for profile and step control and [benchmark CSV](benchmark-csv.md) for metadata and export. The game supplies the workload. For measured GP, keep the original U32 start and drain explicitly before any subsequent send can consume the pending reply.

<!-- page -->

## 12. AGONSELECT: a complete application

### Start with the screen

![AGONSELECT with AGONOIDS selected at 4:3](diagrams/agonoids-4x3.png) ![AGONSELECT with AGONZONE selected at 16:9](diagrams/agonzone-16x9.png)

*Figure 4. Original AGONSELECT 0.1.0 screenshots: AGONOIDS selected at 4:3 (left) and AGONZONE at 16:9 (right). Both files show the 640 × 480 raster before any monitor stretch.*

The selector is small enough to trace from `main` to a single line on the screen. It also has a constraint most games do not: its code, menu choice and return address must survive another program running on the same eZ80.

### Source tour

| File in `agonselect/src/` | Start here to understand |
|---|---|
| `select.h` | `Game` records, the `Preview` context and boundaries between files. |
| `main.c` | Startup, input policy, the `browse` loop and the outer launch loop. |
| `games.c` | Static table, configuration validation, file checks and `launch`. |
| `screen.c` | Palette, text, slot layout, page reuse and completion. |
| `preview.c` | 2D contours and tank projection into the supplied writer. |
| `models.h` | Embedded point arrays, edge indices and a quarter-wave sine table. |

The Makefile selects `cli clock config input mos_env text vdp`. The manifest brings in `decimal`, `display`, `font` and `plot`. The selector links EZ80MATH for projection and builds the add-on for startup and system services. No score, sound or resident bank is needed.

### Install as a MOSlet

Put `bin/agonselect.bin` at **`/mos/agonselect.bin`**. Keep `Moslet$Path` exactly `/mos/`. Put `/agonoids.bin` and `/agonzone.bin` in the SD root. Type `agonselect` or `%RUNBIN /mos/agonselect.bin`. Do not install the selector at the normal application load location.

Use Left/Right to browse, Fire 1, Space or Enter to launch, Q or Escape to exit. Release the controls after returning. Both joystick ports participate.

<!-- page -->

### Trace a turn of the carousel

The static `table` contains a lowercase key, vector label, path, arguments and preview callback for each game. `game_count` is derived from the array. Only the launch strings are configurable. The menu passes a `Preview` with a pen, display profile, origin and size flag to the selected function.

### From a press to two new pages

1. `browse` starts with `previous = 0xff`, requiring a neutral sample. `controls` combines the keyboard and both joysticks, adding Enter and exit keys from the MOS bitmap.
2. A new isolated Right moves by one; Left moves by `game_count − 1`. Taking the result modulo `game_count` wraps at either end. Selection resets the angle to 28, clears a launch error and requests two full redraws.
3. The clock uses two ticks per step, capped at four steps. The byte angle advances by the step count. The current model rotates; the smaller next model uses angle 28. With no ticks and no pending redraw the loop skips rendering.

### Draw the parts that changed

`screen_open` initializes the transport, display profile and a 1,024-byte packet writer, enters graphics and installs a four-colour palette. `screen_draw` places the active preview at `(211,201)` or `(429,201)` by index parity. Its neighbour appears on the other side. The heading uses two offset 36-unit labels. Active and small labels use heights 26 and 14.

The first two frames clear and rebuild the heading, frames, labels, footer and fixed neighbour. After both pages contain these strokes, a black rectangle from `(x−140,113)` to `(x+140,286)` erases only the animation area. A swap followed by `av_vdp_pixel(&video, true)` closes each drawing pass.

### Two preview implementations

**Ship and asteroids.** `ship_preview` draws three asteroid contours and a ship. `contour` rotates local points with Q8 sine and cosine, applies offsets and scale, halves the small version and corrects X about the slot origin. Each contour starts with an absolute MOVE. The ship is scaled by four; one asteroid rotates in the opposite direction.

**Tank.** `tank_preview` rotates 28 vertices about the vertical axis. It derives depth from `256 − (forward >> 1)` and a downward offset from `23 − y + (forward >> 2)`. Zoom is 2 or 1. Two Signed12 calls project each vertex; only the horizontal offset receives aspect correction. Forty indexed edges reuse those coordinates with reversible lines.

The quarter-wave table stores Q14 values. Shifting by six yields Q8 for these small products. This local choice keeps arithmetic compact without imposing the preview's precision on AGONZONE.

<!-- page -->

### Configure and launch a game

`read_config` runs before browsing. It requires the standard MOSlet path and accepts a missing `/mos/agonselect.cfg`. To move AGONZONE to a games directory while leaving AGONOIDS untouched, use this file:

```ini
# /mos/agonselect.cfg
agonzone.path=/games/agonzone.bin
agonzone.args=--aspect=16:9
```

| Setting | Accepted form in 0.1.0 |
|---|---|
| File | ASCII, LF or CRLF, up to 512 bytes. Blank lines and lines beginning with `#` are ignored. Last setting wins. |
| Keys | `agonoids` or `agonzone`, followed by `.path` or `.args`. Omitted keys retain their defaults. |
| Path | At most 63 bytes. Absolute `.bin` outside `/mos/`. Components use letters, digits, `_` or `-`; no empty or relative segments. |
| Arguments | At most 79 bytes. Empty or space-separated `--option` or `--option=value` tokens. Values may also contain `.`, `:` and `/`. No quoting or redirection. |

An unrecognized key or invalid setting stops startup at MOS. A valid path does not guarantee that the file exists. A missing game produces `GAME NOT FOUND` in the carousel. The configuration parser checks argument form, not whether the game offers that switch.

### Follow a complete round trip

1. A press sets a pending launch or exit. Animation continues until **all** relevant controls are released. `browse` then returns an action to `main`.
2. `screen_close` leaves graphics before executing another program. A drawing or close failure stops the selector. A normal exit returns directly to MOS.
3. `launch` rechecks `Moslet$Path`, path and arguments. `ffs_stat` obtains the file size. The selector rejects files larger than `0x70000` bytes.
4. It builds a writable command such as `%RUNBIN /games/agonzone.bin --aspect=16:9`. RUNBIN can modify the command, so the string is copied out of the table. `mos_oscli(cmd, NULL, 0)` is synchronous. A nonzero result maps to `RUNBIN FAILED`.
5. On return the outer loop retains `current` and any error. It reopens the screen and palette, reacquires input, starts a fresh clock, requires neutral controls and rebuilds both pages. It never assumes the previous game preserved VDP state.

The child receives its own arguments. For a common display choice use the MOS variable rather than relying on a selector CLI option being forwarded.

<!-- page -->

### Budget memory across the launch

![MOSlet image and stack above the normal program window](diagrams/memory.svg)

*Figure 5. High addresses at the top. Boundaries are exclusive at the high end of each region. Heights are schematic. MOS notation `&B0000` means `0xB0000`.*

The selector Makefile sets `RAM_START = 0x0B0000`, `RAM_SIZE = 0x006000` and `STACKTOP = 0x0B8000`. Only the first 24 KiB may hold the image and BSS. The next 8 KiB are reserved for a descending stack. In the reference `-Oz` link:

| Check in `bin/agonselect.map` | Value |
|---|---|
| Named BIN + BSS | 20,077 + 1,595 = 21,672 bytes |
| `bss_end` | `0xB54A8` |
| Remaining below `0xB6000` | 2,904 bytes of static headroom |

That headroom is not a stack measurement. Account for the parser's 513-byte local input array, projection arrays, launch command and nested calls along their actual call paths. Recheck stack use on the target after extending the menu.

**Child contract.** Load at `0x40000`. Keep code, data, BSS, work areas and stack below `0xB0000`. Never invoke another MOSlet: it could overwrite the waiting selector. Return normally. The file-size test cannot prove any of these runtime properties. Inspect the child map and test repeated launch and return.

### Add a built-in entry

Add a unique lowercase key, short supported label, absolute path, arguments and callback to `table` in `src/games.c`. Declare the callback in `select.h` and draw into the supplied pen in `preview.c`. Test both sizes, slot parity, page clearing, footer spacing and error text. Rebuild, check the map and exercise both aspect ratios.

**Roadmap boundary.** Version 0.1.0 cannot register new applications in the configuration file. Third-party entries and selectable icons in `agonselect/ROADMAP.md` are proposals. The current carousel shows the active entry and its next neighbour.

<!-- page -->

## 13. AGONOIDS and AGONZONE

Compare the two frames below. In AGONOIDS the ship can turn without moving the playfield. In AGONZONE a turn changes the projected position of every visible obstacle. That difference determines which drawing commands each game can reuse.

![AGONOIDS gameplay with the ship, asteroids and a UFO](diagrams/agonoids-play.png)

*Figure 6. AGONOIDS. The ship and rocks move independently. Each outline can be positioned with a MOVE and drawn by calling a stored program.*

![AGONZONE gameplay with an enemy tank beneath the radar and gunsight](diagrams/agonzone-battle.png)

*Figure 7. AGONZONE. The tank and obstacles share a perspective view. The radar and gunsight use screen coordinates and stay anchored as the camera turns.*

<!-- page -->

### AGONOIDS: moving objects in a wrapping world

Start in `agonoids/src/main.c`. Follow one shot rather than trying to read the entire game in order. The state that matters to collision detection is independent of the screen representation.

1. **Select input.** `game_buttons` preserves the active joystick and keyboard policy. The start gate prevents the button that left the title from firing the first shot. `src/autopilot.c` can also supply controls.
2. **Advance the player.** A ship has a body, a heading, thrust and timers. Rotation wraps across 64 directions. Thrust changes velocity; damping can reduce it. A shot takes the ship's velocity plus a component along its heading.
3. **Allocate and move.** Shots, rocks and particles live in bounded arrays. A free shot slot has zero life. Move live objects at fixed steps and expire short-lived ones. A full pool has a defined cost: until a slot frees up, there is no new projectile.
4. **Resolve a hit.** Test the shot against live rocks, expire it on a hit and update the rock and score. Do this before drawing. An object struck off one side of the display can be close to one on the opposite side.

### Keep the seams consistent

Positions use Q8 subpixel units. A 640-pixel horizontal period is 163,840 of these units. `move` adds signed velocity, then corrects a crossing by one period. The source establishes that a step cannot cross two seams. If you increase velocity or change the map dimensions, recheck this bound.

For collision, consider X positions 638 and 2. Their raw separation is 636 pixels, but the shorter wrapped separation is four. The C reference folds each axis, rejects candidates outside the radius on either axis and compares squared distances. The default target uses `src/hit_adl.asm`; `HIT=ref` and `HIT=combo` select comparison kernels.

### Draw a different representation

The game uploads rock variants and ship poses as relative programs. A moving object can then use an absolute MOVE and a CALL. It draws tiny shots and particles directly. Aspect correction changes local strokes, not velocity or the collision radius. Four resident font banks use IDs 5200–5387 exclusively.

Hyperspace suspends normal ship motion and uses a shared trigger and cooldown. Attract mode saves and restores player settings. Automation disqualifies a run from highscores even after it is turned off. `src/highscore.c` connects the common table to `/agonoids.his`. These decisions belong to the game, not its graphics modules.

<!-- page -->

### AGONZONE: a direct rendering reference

In `agonzone/src/`, `main.c` owns the run loop. Several `.inc` files share its translation unit and static state. `gameplay.c` handles movement, shots and combat. `play.inc` starts sessions; `world.inc` maintains a moving terrain window. `wireframe.c` supplies the projection path. Follow the include chain before moving state or compiling a fragment separately.

### From tank data to visible edges

`tank.inc` holds the standard and super tank vertices. The standard model joins hull rings, turret and gun with indexed edges. The super tank changes the silhouette and gun arrangement. Collision uses game-space geometry rather than projected line density.

Rotate local geometry, combine it with the camera-relative centre, clip against the near plane and project each shared vertex once. Two endpoints outside the same viewport boundary can be rejected immediately. Crossing edges require clipping. Recompute any visibility margins when changing model dimensions or the camera.

### Use two paths through the same scene

| Path | What changes each frame |
|---|---|
| **FULL-R** · direct | The CPU emits the visible sequence of MOVE and DRAW commands. This works even when clipping changes the edge list. |
| **FULL-P** · hybrid | Stable sequences can reuse VDP command prefixes and update XY blocks. Clipped or incompatible sequences still go through the direct path. |

For a box, `object_programs.inc` uses `COPY_REF` to make two views of shared data. SET sees contiguous coordinates; CALL sees those coordinates interleaved with PLOT prefixes. Eight points need 32 update bytes, plus 11 for SET and six for CALL. A five-point pyramid needs 37 bytes in total. These are packet sizes, not speedups.

`tank_program.inc` checks whether the planned sequence is valid before emitting it. Distinct vertices can project to the same pixel, changing a pen shortcut. Compare the expanded strokes, final pen and colour with direct output, not merely how one frame looks.

### Overlap work without losing ownership

In the asynchronous D variant, prepare the next frame while the previous GP is pending. Drain before the first send, even if a 4,096-byte command buffer fills early. Drain again at a scene or timing boundary if necessary. Only one GP may be outstanding. Group setup and release use external fences; release views before their sources.

See `agonzone/docs/ARCHITECTURE.md` for state ownership and `agonzone/docs/VDP.md` for the transport variants. Treat renderer choice and completion policy as independent experimental variables.

<!-- page -->

## 14. Creating your own game

### Build a small playable slice

Start with the triangle project. Make its tip follow a player-controlled point. Choose coordinate units, polling policy, update rate and drawing order before adding more objects.

| Milestone | Work to complete | Observable check |
|---|---|---|
| 1 · Layout | Keep your `Makefile`, `src/`, public game `include/`, tests and assets together. Keep library trees separate. | A clean build needs only documented inputs. |
| 2 · Selection | Add `display`, `clock` and `input` to `plot vdp`. Supply the assembly rule and manifest flags. | The map contains the expected objects and one startup. |
| 3 · Lifecycle | Parse options, prepare storage, enter graphics, draw, swap, exit. Route partial setup failures through cleanup. | Repeated launches leave a usable MOS prompt. |
| 4 · Controls | Choose a port policy, normalize actions, keep levels and edges distinct. | A held start does not fire. One sampled tap causes one event. |
| 5 · Simulation | Fix a step size, seed and pool capacities. Test boundaries and simultaneous hits. | Changing drawing frequency preserves a scripted step trace. |
| 6 · Presentation | Anchor the model and text, draw both pages, then consider partial redraw. | No alternating stale frames; both display aspects look correct. |
| 7 · Measurement | Record bytes, waits, steps and frames separately. Profile one workload at a time. | A proposed improvement survives a repeat run with the same state. |

### Test at three levels

- **Host:** use synthetic ticks, port masks, geometry and injected storage failures. Exercise empty, full and one-byte-short buffers. Include wrap and negative coordinates.
- **Emulator:** boot the intended MOS, exercise real ADL code and copy files back for inspection. Use a graphical emulator for page swaps and sound. A cross-link alone exercises neither.
- **Hardware:** test both ports, different controllers, visible proportions, audio, long frames, score recovery and clean exit. Verify reply support and measure stack headroom on stressful paths.

### Extend the application first

Put the first enemy in a game-owned array. Give it a movement function and a renderer that accepts an `av_plot_writer *`. Keep custom CLI handlers, resource IDs and sound priorities in the game. You can then test movement without a VDP.

Before sharing, install the **packaged** BIN on a clean SD card and follow your own instructions. Keep user scores out of the package.

<!-- page -->

## 15. Building and distributing applications

### Preserve what produced the file

Both games use `make BUILD=release` for `bin/` or `make BUILD=development` for `bin-development/`, benchmarks and metadata. AGONVEC checks use `CONFIG=development`. AGONSELECT has one default build.

Record full commits, changes, SDK, host, flags, modules, final BIN SHA-256 and map. Keep `obj-development/meta/` with the run. Its pre-link ID identifies inputs, not the BIN. Rebuilding from archives without Git metadata can change that ID.

### Export matching sources

From the parent directory:

```sh
mkdir -p build
git -C agonvec archive --format=tar --prefix=agonvec/ \
  ab162d8daf3f5a352b2d13fb5aa0f38930044632 > build/agonvec.tar
sha256sum build/agonvec.tar agonoids/bin/agonoids.bin
```

Repeat with the recorded application and dependency revisions and correct prefixes. `git archive` omits working-tree edits. Preserve scripts, generated-input recipes, installation directions, notices and checksums. Rebuild from clean sibling trees and compare named BINs under identical conditions.

### Replace and relink the runtime

For AGONOIDS, place a compatible modified add-on beside the game. From `agonoids/` run:

```sh
rt=../agonruntime-addon
make BUILD=release HIT=adl AGONRUNTIME_ADDON_DIR="$rt" clean
make BUILD=release HIT=adl AGONRUNTIME_ADDON_DIR="$rt"
```

Check startup, `setflag.o` and private `libagon.a` in the map. See `agonzone/BUILD.md` for AGONZONE.

For AGONSELECT, use `AGONRUNTIME_ADDON_DIR` in a fresh tree to replace the runtime. To replace only the SDK wrapper, use `make OSCLI=../replacement/mos_oscli.o`. Supply a compatible object newer than the SDK's `libagon.a`; otherwise Make can overwrite it with the archive member.

### Package the notices with the code

The applications and AGONVEC use [GPL-3.0-or-later](../LICENSE). Identify the statically linked modified LGPL v3 runtime prominently, retain GPL and LGPL texts, source credits, change notices and applicable MIT and zlib notices. Include EZ80MATH and Signed12 notices when used. AGONSELECT also needs the matching OSCLI wrapper source.

Provide equivalent access alongside downloads to complete matching sources, build and installation materials and relinking instructions at no extra charge. Permit modification and reverse engineering for debugging runtime changes. Follow each project's `THIRD-PARTY-NOTICES.md` and the add-on's distribution and relink instructions.

<!-- page -->

## Appendix: modules and references

### Select by responsibility

Use the [manifest](../mk/agonvec.mk) to resolve the list, rather than discovering source files. `AGONVEC_SELECTED` shows the result. Add `AGONVEC_SOURCES` to your build and apply `AGONVEC_CPPFLAGS` consistently: some selections change shared structures. Track header dependencies and keep object trees separate across profiles and selections.

| Task | Manifest names | Public starting point |
|---|---|---|
| Startup | `cli`, `decimal`, `config`, `mos_env` | [cli.h](../include/agonvec/cli.h), [config.h](../include/agonvec/config.h), [mos_env.h](../include/agonvec/mos_env.h) |
| Timing | `clock`, `stats` | [clock.h](../include/agonvec/clock.h), [mos_clock.h](../include/agonvec/mos_clock.h) |
| Controls | `input`, `input_auto`, `input_cli` | [input.h](../include/agonvec/input.h), [mos_input.h](../include/agonvec/mos_input.h) |
| Random streams | `rng`, `rng16` | [rng.h](../include/agonvec/rng.h), [rng16.h](../include/agonvec/rng16.h) |
| Geometry | `display`, `plot` | [display.h](../include/agonvec/display.h), [plot.h](../include/agonvec/plot.h) |
| Transport | `vdp`, `resident`, `resident_group` | [vdp.h](../include/agonvec/vdp.h), [resident.h](../include/agonvec/resident.h), [resident_group.h](../include/agonvec/resident_group.h) |
| Lettering | `font`, `text`, `text_relative`, `text_fields`, `text_resident` | [font.h](../include/agonvec/font.h), [text.h](../include/agonvec/text.h), [text_relative.h](../include/agonvec/text_relative.h) |
| Scores | `scores`, `scorecodec`, `scorestore`, `scoreedit`, `scoreedit_view`, `scores_view` | [scores.h](../include/agonvec/scores.h), [scoreedit.h](../include/agonvec/scoreedit.h), [scorestore.h](../include/agonvec/scorestore.h) |
| Sound | `audio`, `audio_external`, `audio_diagnostics` | [audio.h](../include/agonvec/audio.h), [audio_external.h](../include/agonvec/audio_external.h) |
| Reports | `csv`, `csv_wide`, `report_platform`, `report_meta`, `benchmark`, `benchmark_csv` | [csv.h](../include/agonvec/csv.h), [benchmark.h](../include/agonvec/benchmark.h), [benchmark_csv.h](../include/agonvec/benchmark_csv.h) |

`benchmark`, `benchmark_csv` and `audio_diagnostics` require `CONFIG=development` before including the fragment. The MOS time sampler is header-only. Assemble target `.asm` sources with `-march=ez80+full` and the appropriate include directory for `agon/mos.inc`. See [BUILD.md](../BUILD.md) for portable substitutions and standalone checks.

### Common configuration choices

| Option or setting | Scope |
|---|---|
| `--aspect=4:3`, `--aspect=16:9` | All three applications. Shared MOS name: `AgonVec$Aspect`. |
| `--seed=42`, `--no-sound` | Both games. Seed range 1…65,535. Neither is a selector switch. |
| `--no-hyperspace-down` | AGONOIDS joystick shortcut only. |
| `--statistics`, `--report` | AGONZONE session summary and optional CSV. |
| `--benchmark` | Development games only; W1 or Quick according to the game. |

<!-- page -->

### Glossary

| Term | Meaning in this guide |
|---|---|
| ADL | eZ80 Address and Data Long mode, using 24-bit addressing. |
| BSS / DATA | Zero-initialized static storage / initialized writable storage. |
| CALL | Here, a VDP command to execute an existing buffered program. |
| Fence | An ordered request and reply used to establish a specific point of progress. |
| GP | General Poll. Its echo confirms command progress, not physical scanout. |
| MOS / MOSlet | Agon system software / a command program loaded into the MOSlet region. |
| OSCLI | MOS command execution interface used to launch a child synchronously. |
| PLOT | A drawing command with a mode and two signed coordinate components. |
| Q8 / Q14 | Integer representations scaled by 256 / 16,384. |
| Resident | Kept for reuse. A VDP program occupies VDP storage; the selector remains in eZ80 memory. |
| VBlank / VDP | Vertical blanking interval / video display processor. |

### Reading list and source identity

Use these application snapshots with the library revisions in chapter 3.

| Project | Read next |
|---|---|
| AGONVEC | [README](../README.md), [BUILD](../BUILD.md), [design](../DESIGN.md) and [module headers](../include/agonvec/). |
| AGONRUNTIME-ADDON | `agonruntime-addon/README.md` and `BUILD.md` for the runtime subset and relinking. |
| EZ80MATH | `ez80math/public/ez80math.h`, `BUILD.md` and `docs/SIGNED12.md`. |
| AGONSELECT | `agonselect/README.md`, `agonselect.cfg.example`, `THIRD-PARTY-NOTICES.md` and `ROADMAP.md`. |
| AGONOIDS | `agonoids/README.md`, `RELINK.md`, `tests/README.md` and `optimization/BENCHMARK.md`. |
| AGONZONE | `agonzone/BUILD.md`, `GUIDE.md` and `docs/` for architecture, projection, VDP, benchmarks and performance. |

```text
agonoids   0.3.0  56105b295b77f4181d04ecd0b33b0499b1d4c39c
agonzone   0.3.0  a318476828dcdcb277bf9b4a5d2b4395d9097cc8
agonselect 0.1.0  1ac5aba3fb091e93bf1ce9bcb96c4b982a237f5d
```

Screenshots: AGONSELECT and AGONOIDS (`screenshots/`), AGONZONE (`docs/screenshots/`), Tobias Erichsen, 2026. See the selector's notices for model credits. Guide and examples: [GPL-3.0-or-later](../LICENSE).

