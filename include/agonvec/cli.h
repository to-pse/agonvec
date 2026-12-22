/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_CLI_H
#define AGONVEC_CLI_H

#include <agonvec/config.h>
#include <stdint.h>
#ifdef AGONVEC_INPUT_CLI
#include <agonvec/input.h>
#endif

typedef enum {
    AV_CLI_OK, AV_CLI_HELP, AV_CLI_VERSION,
    AV_CLI_UNKNOWN, AV_CLI_MISSING, AV_CLI_INVALID, AV_CLI_BAD_ARGUMENT
} av_cli_status;

typedef struct {
    av_config_cli config;
    uint16_t seed;    /* 0 = omitted; explicit seeds are 1..65535 */
    int error_index;  /* argv index, 0 if no offending token */
#ifdef AGONVEC_INPUT_CLI
    av_input_options input;  /* Keep ctx available for benchmark and game options. */
#endif
} av_cli_args;

typedef struct {
    const char *name;    /* unique, without -- or = */
    const char *values;  /* help syntax, NULL for a flag */
    const char *help;
    av_cli_status (*apply)(av_cli_args *args, void *ctx, const char *value);
} av_cli_option;

#ifdef AGONVEC_CLI_OPTIONAL_VALUES
/* Tag the help syntax without changing the layout of existing descriptors. */
#define AV_CLI_OPTIONAL(syntax) "\001[=" syntax "]"
#endif

extern const av_cli_option av_cli_help, av_cli_version, av_cli_aspect, av_cli_seed;
#ifdef AGONVEC_INPUT_CLI
extern const av_cli_option av_cli_joystick, av_cli_controls;
#endif

/* NULL-terminated option list. Handlers write to scratch state only.
 * Consume the parsed settings and ctx only on AV_CLI_OK. */
av_cli_status av_cli_parse(av_cli_args *out, int argc, char *const argv[],
                           const av_cli_option *const options[], void *ctx);

typedef void (*av_cli_write)(void *ctx, const char *text);
void av_cli_print_help(const av_cli_option *const options[], av_cli_write write, void *ctx);
/* libraries: optional NULL-terminated list of "name version" strings. */
void av_cli_print_version(const char *game, const char *version,
                          const char *const libraries[], av_cli_write write, void *ctx);

#endif
