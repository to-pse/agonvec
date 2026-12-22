/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/input_auto.h>

bool av_input_detect_begin(av_input_detection *state, av_input_options *options,
                           bool benchmark)
{
    state->port = AV_JOY_NONE;  /* Wait for all eligible buttons to come up. */
    state->buttons = 0;
    if (benchmark || options->joystick == AV_JOY_NONE) {
        if (options->joystick == AV_JOY_AUTO) options->joystick = AV_JOY_BOTH;
        if (options->controls == AV_CONTROLS_AUTO) options->controls = AV_CONTROLS_BOTH;
        return false;
    }
    return options->joystick == AV_JOY_AUTO || options->controls == AV_CONTROLS_AUTO;
}

bool av_input_detect_poll(av_input_detection *state, av_input_options *options,
                          const av_input_sample *sample)
{
    uint8_t a = options->joystick == AV_JOY_2 ? 0 : sample->joy1 & AV_INPUT_FIRE;
    uint8_t b = options->joystick == AV_JOY_1 ? 0 : sample->joy2 & AV_INPUT_FIRE;
    if (state->port == AV_JOY_NONE) {
        if (!a && !b) state->port = AV_JOY_AUTO;  /* Armed. */
        return false;
    }
    if (a || b) {
        uint8_t port = a ? AV_JOY_1 : AV_JOY_2;
        if ((a && b) || (state->port != AV_JOY_AUTO && state->port != port)) {
            /* A second port before a clean release invalidates the gesture. */
            state->port = AV_JOY_NONE;
            state->buttons = 0;
        } else {
            state->port = port;
            state->buttons |= a | b;
        }
        return false;
    }
    if (!state->buttons) return false;
    if (options->joystick == AV_JOY_AUTO) options->joystick = state->port;
    if (options->controls == AV_CONTROLS_AUTO)
        options->controls = state->buttons == AV_INPUT_FIRE
            ? AV_CONTROLS_2BUTTON : AV_CONTROLS_1BUTTON;
    return true;
}
