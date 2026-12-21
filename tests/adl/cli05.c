/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/cli.h>
#include <agonvec/mos_env.h>
#include <agon/mos.h>
#include <string.h>
#include "../decimal_cases.h"

static void emit(void *ctx, const char *text)
{
    (void)ctx;
    mos_putstring(text);
}

static void number(uint16_t value)
{
    char digits[6];
    char *end = digits + sizeof digits;
    *--end = 0;
    do {
        *--end = '0' + value % 10;
        value /= 10;
    } while (value);
    mos_putstring(end);
}

static av_cli_status lives(av_cli_args *args, void *ctx, const char *value)
{
    (void)args;
    return av_decimal_u32(value, strlen(value), 1, 99, ctx) ? AV_CLI_OK : AV_CLI_INVALID;
}

static const av_cli_option life_option = {"lives", "N", "1..99", lives};
static const av_cli_option *const options[] = {
    &av_cli_help, &av_cli_version, &av_cli_aspect, &av_cli_seed, &life_option, NULL
};

int main(int argc, char **argv)
{
    const char *failure = decimal_cases();
    if (failure) {
        mos_putstring("decimal FAIL: ");
        mos_putstring(failure);
        mos_putstring("\r\n");
        return 0;
    }
    mos_putstring("decimal OK\r\n");
    av_cli_args args;
    uint32_t count = 0;
    av_cli_status status = av_cli_parse(&args, argc, argv, options, &count);
    if (status == AV_CLI_HELP) {
        av_cli_print_help(options, emit, NULL);
    } else if (status == AV_CLI_VERSION) {
        av_cli_print_version("CLI05", "1", NULL, emit, NULL);
    } else if (status != AV_CLI_OK) {
        mos_putstring(status == AV_CLI_MISSING ? "missing " :
                      status == AV_CLI_UNKNOWN ? "unknown " : "invalid ");
        number(args.error_index);
        mos_putstring("\r\n");
    } else {
        av_config c;
        if (av_config_resolve(&c, &args.config, NULL, av_mos_env_read, NULL) != AV_CONFIG_OK) {
            mos_putstring("resolve FAIL\r\n");
            return 0;
        }
        mos_putstring(c.aspect.value == AV_ASPECT_4_3 ? "4:3 " : "16:9 ");
        mos_putstring(c.aspect.origin.source == AV_SOURCE_CLI ? "CLI" :
                      c.aspect.origin.source == AV_SOURCE_ENV ? "ENV" : "DEFAULT");
        mos_putstring(" seed=");
        number(args.seed);
        mos_putstring(" lives=");
        number((uint16_t)count);
        mos_putstring("\r\n");
    }
    return 0;
}
