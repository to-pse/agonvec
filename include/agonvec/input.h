/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_INPUT_H
#define AGONVEC_INPUT_H

#include <agonvec/clock.h>

enum {
    AV_INPUT_UP = 1, AV_INPUT_DOWN = 2, AV_INPUT_LEFT = 4, AV_INPUT_RIGHT = 8,
    AV_INPUT_FIRE1 = 16, AV_INPUT_FIRE2 = 32,
    AV_INPUT_DIRECTIONS = 15, AV_INPUT_FIRE = 48
};

enum { AV_JOY_BOTH, AV_JOY_1, AV_JOY_2, AV_JOY_NONE, AV_JOY_AUTO };
enum { AV_CONTROLS_BOTH, AV_CONTROLS_1BUTTON, AV_CONTROLS_2BUTTON, AV_CONTROLS_AUTO };

/* Zero selects both ports and both buttons. Controls describe the game's
 * choice of layout; never discard a physical button before mapping it. */
typedef struct {
    uint8_t joystick, controls;
} av_input_options;

typedef struct {
    uint8_t keys, joy1, joy2;
} av_input_sample;

/* MOS keyboard bitmap (16 bytes), active-low getJoystickButtons() word.
 * The keyboard contributes the cursor keys and Space. */
void av_input_read(av_input_sample *out, const volatile uint8_t *map, uint16_t raw);

/* Preserve opposite bits for games that use them as independent actions. */
static inline uint8_t av_input_union(const av_input_sample *sample, uint8_t joystick)
{
    uint8_t bits = sample->keys;
    if (joystick == AV_JOY_BOTH || joystick == AV_JOY_1) bits |= sample->joy1;
    if (joystick == AV_JOY_BOTH || joystick == AV_JOY_2) bits |= sample->joy2;
    return bits;
}

static inline uint8_t av_input_merge(const av_input_sample *sample, uint8_t joystick)
{
    uint8_t bits = av_input_union(sample, joystick);
    if ((bits & 3) == 3) bits &= ~3;
    if ((bits & 12) == 12) bits &= ~12;
    return bits;
}

/* Seed blocked with the buttons held on entry. Each re-arms on release. */
static inline uint8_t av_input_gate(uint8_t *blocked, uint8_t held)
{
    *blocked &= held;
    return held & ~*blocked;
}

/* Zero-initialize, or seed held to suppress initial presses. */
typedef struct {
    uint8_t held, pressed, released;
} av_input_edges;

static inline void av_input_update(av_input_edges *edges, uint8_t held)
{
    edges->pressed |= held & ~edges->held;
    edges->released |= edges->held & ~held;
    edges->held = held;
}

/* Call after delivering the edges, not after sampling. */
static inline void av_input_consume(av_input_edges *edges)
{
    edges->pressed = edges->released = 0;
}

typedef struct {
    av_tick start;
    uint8_t held;
    bool repeating;
} av_input_repeat;

/* Zero-initialize. Returns repeats only; combine with the press edges.
 * Pass the chosen subset of held bits. At most one repeat per sample. */
static inline uint8_t av_input_repeat_poll(av_input_repeat *repeat, uint8_t held,
                                           av_tick now, av_tick delay, av_tick interval)
{
    if (held != repeat->held) {
        repeat->held = held;
        repeat->repeating = false;
        av_restart(&repeat->start, now);
        return 0;
    }
    if (!held || !interval) return 0;
    av_tick wait = repeat->repeating ? interval : delay;
    av_tick elapsed = av_elapsed(now, repeat->start);
    if (elapsed < wait) return 0;
    /* Keep the cadence on a late poll; skip a backlog after a stall. */
    av_tick late = elapsed - wait;
    repeat->start = late < interval ? av_elapsed(now, late) : now;
    repeat->repeating = true;
    return held;
}

#endif
