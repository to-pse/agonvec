/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/cli.h>
#include <string.h>

static av_cli_status joystick(av_cli_args *args, void *ctx, const char *value)
{
    (void)ctx;
    if (!strcmp(value, "both")) args->input.joystick = AV_JOY_BOTH;
    else if (!strcmp(value, "1")) args->input.joystick = AV_JOY_1;
    else if (!strcmp(value, "2")) args->input.joystick = AV_JOY_2;
    else if (!strcmp(value, "none")) args->input.joystick = AV_JOY_NONE;
    else if (!strcmp(value, "auto")) args->input.joystick = AV_JOY_AUTO;
    else return AV_CLI_INVALID;
    return AV_CLI_OK;
}

static av_cli_status controls(av_cli_args *args, void *ctx, const char *value)
{
    (void)ctx;
    if (!strcmp(value, "both")) args->input.controls = AV_CONTROLS_BOTH;
    else if (!strcmp(value, "1button")) args->input.controls = AV_CONTROLS_1BUTTON;
    else if (!strcmp(value, "2button")) args->input.controls = AV_CONTROLS_2BUTTON;
    else if (!strcmp(value, "auto")) args->input.controls = AV_CONTROLS_AUTO;
    else return AV_CLI_INVALID;
    return AV_CLI_OK;
}

const av_cli_option av_cli_joystick = {
    "joystick", "both|1|2|none|auto", "Joystick ports", joystick
};
const av_cli_option av_cli_controls = {
    "controls", "both|1button|2button|auto", "Fire button layout", controls
};
