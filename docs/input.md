# Keyboard and joystick input

Select `input` for [sampling and masks](../include/agonvec/input.h).
`input_cli` adds [CLI](cli.md) options; `input_auto` adds non-blocking
selection. Both include `input` and can be selected independently.
Release gates, edges and repeat are inline. Repeat uses the header-only
[tick helpers](clock.md), with no clock or benchmark object required.

## Interactive test

Run `make inputtest` and copy `build/adl/release/inputtest.bin` to the
SD card. Use a single-buffered MOS text display with at least 40 columns
and 21 rows. The program keeps the current mode.

```text
RUNBIN inputtest.bin
RUNBIN inputtest.bin --joystick=auto --controls=auto
```

The [options below](#options-and-interactive-selection) default to `both`.
Both physical ports remain visible even with `--joystick=none`. Brackets
mark held buttons. Use the cursor keys and Space for keyboard input.
`GPIO` is the unchanged 16-bit word: a zero bit means pressed. The port,
`Keys` and `Merged` masks use **set** bits for active inputs. In hex:
`01` up, `02` down, `04` left, `08` right, `10` fire 1, `20` fire 2.
`Merged` includes the keyboard and selected ports, cancelling opposites.
The controls setting labels the layout without remapping buttons.
`+` and `-` retain the last press and release masks separately for each
port and the merge. `--` means no edge yet.

For `auto`, release the fire buttons, press the available buttons together
on one stick, then release. The display shows the observed port and fire
mask. **R** repeats the requested detection, or starts detection of both
settings if no interactive choice was requested. **Esc** returns to MOS
even while waiting for release.

## Sample once, consume on update

On ADL, call `av_mos_input_init()` once and keep its `const volatile
uint8_t *` result. It sets the joystick pins to inputs and obtains the
live MOS keyboard bitmap. Each `av_mos_input_read` reads both ports in
one `getJoystickButtons()` call and five bitmap bytes. The sample belongs
to the caller. The separate GPIO and keyboard reads are not atomic.

```c
#include <agonvec/mos_input.h>

void sample_player(const volatile uint8_t *map, const av_input_options *options,
                   av_input_sample *sample, av_input_edges *edges)
{
    av_mos_input_read(sample, map);
    av_input_update(edges, av_input_merge(sample, options->joystick));
}

void update_player(uint8_t held, uint8_t pressed, uint8_t released);

void run_updates(av_input_edges *edges, uint8_t due)
{
    for (uint8_t i = 0; i < due; ++i) {
        update_player(edges->held, edges->pressed, edges->released);
        av_input_consume(edges);
    }
}
```

Zero-initialize `av_input_options` and `av_input_edges`. Pass the count
from `av_clock_advance` or the game's own scheduler. With no update,
pending edges survive. After the first update, only `held` remains.
A sampled tap can set both `pressed` and `released`. Multiple transitions
of one kind coalesce; there is no ordering or history. Changes entirely
between polls cannot be recovered.

`sample.keys`, `.joy1` and `.joy2` remain independent. Bits 0…5 are
`AV_INPUT_UP`, `DOWN`, `LEFT`, `RIGHT`, `FIRE1`, `FIRE2` (all prefixed
`AV_INPUT_`). `AV_INPUT_DIRECTIONS` and `AV_INPUT_FIRE` select groups.
The keyboard supplies the cursor keys and Space (`FIRE1`). Read extra
keys from the same bitmap as needed; the game chooses any second key,
fallback or action. For keyboard-only operation without GPIO access use
`mos_getkbmap()` once and `av_input_read(sample, map, UINT16_MAX)`.
For synthetic samples pass a 16-byte map and an active-low port word.

`av_input_merge` always includes the keyboard and cancels opposite
directions on each axis. `av_input_union` retains opposites for games
that assign separate actions to them. To distinguish simultaneous presses
on different devices, update separate edge states **before** merging.
To ignore buttons already held on entry, seed a byte `blocked` with those
bits and pass `av_input_gate(&blocked, held)` to the edge tracker. Each
blocked bit re-arms on release.

## Options and interactive selection

With `input_cli`, list `&av_cli_joystick` and `&av_cli_controls` in the
game's `av_cli_option` list. On `AV_CLI_OK` use `args.input`. The parser's
context stays available for game or benchmark options. Apply the manifest
flags to **all** translation units because `av_cli_args` gains two bytes.

| Option | Meaning |
|---|---|
| `--joystick=both` (default), `1`, `2`, `none`, `auto` | Both ports, one port, keyboard only, or an interactive choice. Unresolved `auto` contributes no joystick to the merge. |
| `--controls=both` (default), `1button`, `2button`, `auto` | Accept both buttons, explicitly request the game's one- or two-button layout, or use the observed count. The raw bits are always preserved. |

With [input_auto](../include/agonvec/input_auto.h), call
`av_input_detect_begin(&d, &options, benchmark_active)` once. If it returns
`true`, show the game's prompt and call
`av_input_detect_poll(&d, &options, &sample)` with the entry sample and
each new sample until it returns `true`. Keep `options` unchanged between
calls. If the detector is omitted, the game must resolve or reject `auto`
before play.

Release all eligible fire buttons first. Press the desired port's fire
buttons together, then release them. The gesture collects the union of
observed fire bits until release. A second eligible port before a clean
release cancels the gesture; release both and retry. Directions and keys
do not select a port. A fixed port excludes the other. Only `auto` fields
change: controls-only detection with `both` leaves both ports active.
`d.port` and `d.buttons` identify the gesture, including a lone `FIRE2`.
This observes a user's choice, not hardware capabilities. The game owns
timeouts and cancellation. For benchmarks and keyboard-only operation,
begin resolves any `auto` to `both` without entering detection.

## Optional repeat

Zero-initialize one `av_input_repeat` per independently repeating group.
Poll on every input sample, before consuming edges. For example:

```c
#include <agonvec/input.h>

uint8_t navigation(av_input_repeat *r, const av_input_edges *e, av_tick now)
{
    uint8_t held = e->held & AV_INPUT_DIRECTIONS;
    return (e->pressed & AV_INPUT_DIRECTIONS) |
           av_input_repeat_poll(r, held, now, 36, 10);
}
```

This matches a delay of 18 two-tick updates and a period of five.
The function returns **repeats only**. A changed mask restarts the delay;
release stops it. A zero interval disables repeat. Use elapsed ticks
shorter than one counter revolution. A late poll keeps the cadence if
less than one period late; longer stalls restart it without a burst.
Deliver menu events immediately or retain them until the relevant update.

On ADL a sample and an edge state each cost 3 bytes, options and detection
2 each, repeat 5 and the bitmap pointer 3. Fab CLI's Fake VDP returned
`GPIO=0000` with no player in our check. Active-low inputs then appear
held; this environment cannot validate physical release or button wiring.
