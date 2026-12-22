/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Common option conventions from AGONOIDS options.c and AGONZONE main.c. */
#include <agonvec/cli.h>
#include <agonvec/decimal.h>
#include <agonvec/version.h>
#include <string.h>

#ifdef AGONVEC_CLI_OPTIONAL_VALUES
#define OPTIONAL(values) ((values)[0] == '\001')
#else
#define OPTIONAL(values) 0
#endif

static av_cli_status help(av_cli_args *args, void *ctx, const char *value)
{
    (void)args; (void)ctx; (void)value;
    return AV_CLI_HELP;
}

static av_cli_status version(av_cli_args *args, void *ctx, const char *value)
{
    (void)args; (void)ctx; (void)value;
    return AV_CLI_VERSION;
}

static av_cli_status aspect(av_cli_args *args, void *ctx, const char *value)
{
    (void)ctx;
    if (!strcmp(value, "4:3")) args->config.aspect = AV_ASPECT_4_3;
    else if (!strcmp(value, "16:9")) args->config.aspect = AV_ASPECT_16_9;
    else return AV_CLI_INVALID;
    return AV_CLI_OK;
}

static av_cli_status seed(av_cli_args *args, void *ctx, const char *value)
{
    (void)ctx;
    uint32_t number;
    if (!av_decimal_u32(value, strlen(value), 1, UINT16_MAX, &number))
        return AV_CLI_INVALID;
    args->seed = (uint16_t)number;
    return AV_CLI_OK;
}

const av_cli_option av_cli_help = {"help", NULL, "Show options", help};
const av_cli_option av_cli_version = {"version", NULL, "Show versions", version};
const av_cli_option av_cli_aspect = {"aspect", "4:3|16:9", "Display ratio", aspect};
const av_cli_option av_cli_seed = {"seed", "N", "Fixed seed 1..65535", seed};

static const av_cli_option *find(const av_cli_option *const options[], const char *arg,
                                 const char **value)
{
    if (arg[0] != '-' || arg[1] != '-') return NULL;
    for (; *options; ++options) {
        const char *name = (*options)->name, *p = arg + 2;
        while (*name && *name == *p) {
            ++name;
            ++p;
        }
        if (!*name && (!*p || *p == '=')) {
            *value = *p ? p + 1 : NULL;
            return *options;
        }
    }
    return NULL;
}

av_cli_status av_cli_parse(av_cli_args *out, int argc, char *const argv[],
                           const av_cli_option *const options[], void *ctx)
{
    if (!out) return AV_CLI_BAD_ARGUMENT;
    *out = (av_cli_args){0};
    if (!options || argc < 0 || (argc && !argv)) return AV_CLI_BAD_ARGUMENT;
    for (int i = 1; i < argc; ++i) {
        out->error_index = i;
        if (!argv[i]) return AV_CLI_BAD_ARGUMENT;
        const char *value;
        const av_cli_option *option = find(options, argv[i], &value);
        if (!option) return AV_CLI_UNKNOWN;
        if (option->values) {
            if (OPTIONAL(option->values)) {
                if (value && !*value) return AV_CLI_INVALID;
            } else if (!value || !*value) return AV_CLI_MISSING;
        } else if (value) return AV_CLI_INVALID;
        av_cli_status result = option->apply(out, ctx, value);
        if (result == AV_CLI_HELP || result == AV_CLI_VERSION) out->error_index = 0;
        if (result != AV_CLI_OK) return result;
    }
    out->error_index = 0;
    return AV_CLI_OK;
}

void av_cli_print_help(const av_cli_option *const options[], av_cli_write write, void *ctx)
{
    for (; *options; ++options) {
        const av_cli_option *option = *options;
        write(ctx, "--");
        write(ctx, option->name);
        if (option->values) {
            if (OPTIONAL(option->values)) {
                write(ctx, option->values + 1);
            } else {
                write(ctx, "=");
                write(ctx, option->values);
            }
        }
        write(ctx, "  ");
        write(ctx, option->help);
        write(ctx, "\r\n");
    }
}

void av_cli_print_version(const char *game, const char *version_text,
                          const char *const libraries[], av_cli_write write, void *ctx)
{
    write(ctx, game);
    write(ctx, " ");
    write(ctx, version_text);
    write(ctx, "\r\nagonvec " AGONVEC_VERSION "\r\n");
    if (libraries) {
        for (; *libraries; ++libraries) {
            write(ctx, *libraries);
            write(ctx, "\r\n");
        }
    }
}
