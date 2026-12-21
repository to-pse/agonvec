/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/cli.h>
#include <agonvec/decimal.h>
#include <agonvec/version.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

typedef struct { uint32_t lives; bool practice; } game_args;

static av_cli_status lives(av_cli_args *args, void *ctx, const char *value)
{
    (void)args;
    game_args *game = ctx;
    return av_decimal_u32(value, strlen(value), 1, 99, &game->lives)
        ? AV_CLI_OK : AV_CLI_INVALID;
}

static av_cli_status practice(av_cli_args *args, void *ctx, const char *value)
{
    (void)args;
    CHECK(!value);
    ((game_args *)ctx)->practice = true;
    return AV_CLI_OK;
}

static const av_cli_option life_option = {"lives", "N", "1..99", lives};
static const av_cli_option practice_option = {"practice", NULL, "Practice", practice};
static const av_cli_option *const options[] = {
    &av_cli_help, &av_cli_version, &av_cli_seed, &av_cli_aspect,
    &life_option, &practice_option, NULL
};
static const av_cli_option *const limited[] = {&av_cli_help, &life_option, NULL};

static void arguments(void)
{
    av_cli_args a;
    game_args g = {0};
    char *args[] = {"test", "--seed=42", "--practice", "--aspect=16:9",
                    "--lives=01", "--seed=65535", "--aspect=4:3", "--lives=99"};
    CHECK(av_cli_parse(&a, 1, args, options, &g) == AV_CLI_OK);
    CHECK(!a.seed && !a.error_index && a.config.aspect == AV_ASPECT_UNSET);
    CHECK(av_cli_parse(&a, 5, args, options, &g) == AV_CLI_OK);
    CHECK(a.seed == 42 && a.config.aspect == AV_ASPECT_16_9 && g.lives == 1 && g.practice);
    CHECK(av_cli_parse(&a, 8, args, options, &g) == AV_CLI_OK);
    CHECK(a.seed == 65535 && a.config.aspect == AV_ASPECT_4_3 && g.lives == 99);
    CHECK(av_cli_parse(&a, 2, args, limited, &g) == AV_CLI_UNKNOWN && a.error_index == 1);
    CHECK(av_cli_parse(&a, 0, NULL, options, &g) == AV_CLI_OK && !a.seed);
    CHECK(av_cli_parse(&a, 1, NULL, options, &g) == AV_CLI_BAD_ARGUMENT);
    char *request[] = {"test", "--help", "--bad"};
    CHECK(av_cli_parse(&a, 3, request, options, &g) == AV_CLI_HELP && !a.error_index);
    request[1] = "--version";
    CHECK(av_cli_parse(&a, 3, request, options, &g) == AV_CLI_VERSION && !a.error_index);
    CHECK(av_cli_parse(&a, 2, request, limited, &g) == AV_CLI_UNKNOWN);

    static const struct { char *arg; av_cli_status status; } errors[] = {
        {"", AV_CLI_UNKNOWN}, {"-h", AV_CLI_UNKNOWN}, {"foo", AV_CLI_UNKNOWN},
        {"--seedling=1", AV_CLI_UNKNOWN}, {"--Seed=1", AV_CLI_UNKNOWN},
        {"--benchmark", AV_CLI_UNKNOWN}, {"--report", AV_CLI_UNKNOWN},
        {"--help=", AV_CLI_INVALID}, {"--practice=on", AV_CLI_INVALID},
        {"--seed", AV_CLI_MISSING}, {"--seed=", AV_CLI_MISSING},
        {"--aspect", AV_CLI_MISSING}, {"--aspect=", AV_CLI_MISSING},
        {"--lives", AV_CLI_MISSING}, {"--lives=100", AV_CLI_INVALID},
        {"--aspect=4:3x", AV_CLI_INVALID}, {"--aspect=16x9", AV_CLI_INVALID},
        {"--seed=0", AV_CLI_INVALID}, {"--seed=65536", AV_CLI_INVALID},
        {"--seed=4294967297", AV_CLI_INVALID}, {"--seed=1x", AV_CLI_INVALID},
        {"--seed=+3", AV_CLI_INVALID}, {"--seed= 3", AV_CLI_INVALID},
        {NULL, AV_CLI_BAD_ARGUMENT}
    };
    for (size_t i = 0; i < sizeof errors / sizeof errors[0]; ++i) {
        char *bad[] = {"test", "--seed=1", errors[i].arg, "--seed=2"};
        CHECK(av_cli_parse(&a, 4, bad, options, &g) == errors[i].status);
        CHECK(a.error_index == 2);
    }
}

static void append(void *ctx, const char *text)
{
    char *buffer = ctx;
    CHECK(strlen(buffer) + strlen(text) < 256);
    strcat(buffer, text);
}

static void output(void)
{
    char text[256] = "";
    av_cli_print_help(limited, append, text);
    CHECK(!strcmp(text, "--help  Show options\r\n--lives=N  1..99\r\n"));
    text[0] = 0;
    av_cli_print_help(options, append, text);
    CHECK(strstr(text, "--aspect=4:3|16:9") && strstr(text, "--seed=N") &&
          strstr(text, "1..65535") && strstr(text, "--practice  ") && !strstr(text, "benchmark"));
    text[0] = 0;
    av_cli_print_version("Game", "1.2", NULL, append, text);
    CHECK(!strcmp(text, "Game 1.2\r\nagonvec " AGONVEC_VERSION "\r\n"));
    text[0] = 0;
    const char *libs[] = {"One 1", "Two 2", NULL};
    av_cli_print_version("Game", "1.2", libs, append, text);
    CHECK(!strcmp(text, "Game 1.2\r\nagonvec " AGONVEC_VERSION "\r\nOne 1\r\nTwo 2\r\n"));
}

#ifdef TEST_CONFIG
typedef struct { unsigned reads, aspects; } environment;

static av_env_status reader(void *ctx, const char *name, char *dst, size_t capacity)
{
    environment *env = ctx;
    ++env->reads;
    if (strcmp(name, "AgonVec$Aspect")) return AV_ENV_MISSING;
    ++env->aspects;
    CHECK(capacity >= sizeof "16:9");
    strcpy(dst, "16:9");
    return AV_ENV_OK;
}

static av_cli_status start(int argc, char **argv, av_config *snapshot, environment *env)
{
    av_cli_args parsed;
    game_args game = {0};
    av_cli_status status = av_cli_parse(&parsed, argc, argv, options, &game);
    if (status == AV_CLI_OK)
        CHECK(av_config_resolve(snapshot, &parsed.config, NULL, reader, env) == AV_CONFIG_OK);
    return status;
}

static void integration(void)
{
    av_config c;
    environment env = {0};
    char *args[] = {"test", "--aspect=4:3", "--seed=0"};
    CHECK(start(3, args, &c, &env) == AV_CLI_INVALID && !env.reads);
    CHECK(start(2, args, &c, &env) == AV_CLI_OK && !env.aspects && env.reads == 4);
    CHECK(c.aspect.value == AV_ASPECT_4_3 && c.aspect.origin.source == AV_SOURCE_CLI &&
          c.aspect.origin.status == AV_ENV_SKIPPED);
    CHECK(start(1, args, &c, &env) == AV_CLI_OK && env.aspects == 1);
    CHECK(c.aspect.value == AV_ASPECT_16_9 && c.aspect.origin.source == AV_SOURCE_ENV);
    args[1] = "--aspect=5:4";
    env = (environment){0};
    CHECK(start(2, args, &c, &env) == AV_CLI_INVALID && !env.reads);
}
#endif

int main(void)
{
    arguments();
    output();
#ifdef TEST_CONFIG
    integration();
#endif
    puts("cli: OK");
    return 0;
}
