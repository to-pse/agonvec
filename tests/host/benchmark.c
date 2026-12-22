/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static const av_benchmark_profile profiles[] = {
    {"quick", 71, 3600, 42, true, AV_BENCHMARK_STEPS | AV_BENCHMARK_SEED},
    {"full", 3, 80000, 123, true, AV_BENCHMARK_SEED},
    {"audio", 5, 0, 0, true, 0},
    {"custom", 9, 64, 1, false, AV_BENCHMARK_STEPS},
    {0}
};
static const av_cli_option *const options[] = {
    &av_cli_help, &av_cli_benchmark, &av_cli_benchmark_steps, &av_cli_seed, &av_cli_aspect, NULL
};

static av_cli_status parse(av_cli_args *args, av_benchmark_cli *request, char **argv)
{
    int argc = 0;
    while (argv[argc]) ++argc;
    *request = (av_benchmark_cli){0};
    return av_cli_parse(args, argc, argv, options, request);
}

#define ARGS(...) ((char *[]){"test", __VA_ARGS__, NULL})

static av_benchmark_status resolve(av_benchmark_result *out, char **argv)
{
    av_cli_args args;
    av_benchmark_cli request;
    CHECK(parse(&args, &request, argv) == AV_CLI_OK);
    return av_benchmark_resolve(out, profiles, &request, &args);
}

static void selection(void)
{
    av_benchmark_result r;
    CHECK(resolve(&r, ARGS("--benchmark")) == AV_BENCHMARK_OK);
    CHECK(r.profile == profiles && r.profile->id == 71 && r.steps == 3600 && r.seed == 42);
    CHECK(r.reference && !r.modified);
    CHECK(resolve(&r, ARGS("--benchmark=full")) == AV_BENCHMARK_OK);
    CHECK(r.profile->id == 3 && r.steps == 80000 && r.seed == 123 && r.reference);
    CHECK(resolve(&r, ARGS("--benchmark=Full")) == AV_BENCHMARK_UNKNOWN_PROFILE);
    CHECK(r.profile->id == 3 && r.steps == 80000 && r.seed == 123 && r.reference);
    CHECK(resolve(&r, ARGS("--benchmark=3600")) == AV_BENCHMARK_UNKNOWN_PROFILE);
    CHECK(resolve(&r, ARGS("--benchmark=full", "--benchmark")) == AV_BENCHMARK_OK);
    CHECK(r.profile == profiles);
    CHECK(resolve(&r, ARGS("--benchmark", "--benchmark=custom")) == AV_BENCHMARK_OK);
    CHECK(!r.reference && !r.modified && r.steps == 64);
    CHECK(resolve(&r, ARGS("--benchmark-steps=12")) == AV_BENCHMARK_NOT_REQUESTED);
    CHECK(resolve(&r, ARGS("--seed=42")) == AV_BENCHMARK_OK);
    CHECK(!r.profile && !r.steps && !r.seed && !r.modified && !r.reference);
}

static void overrides(void)
{
    av_benchmark_result r;
    CHECK(resolve(&r, ARGS("--seed=42", "--benchmark-steps=03600", "--benchmark=quick"))
          == AV_BENCHMARK_OK);
    CHECK(r.reference && !r.modified);
    CHECK(resolve(&r, ARGS("--benchmark=full", "--seed=65535")) == AV_BENCHMARK_OK);
    CHECK(!r.reference && r.modified && r.seed == 65535 && r.steps == 80000);
    CHECK(resolve(&r, ARGS("--benchmark-steps=1", "--benchmark")) == AV_BENCHMARK_OK);
    CHECK(!r.reference && r.modified && r.steps == 1 && r.seed == 42);
    CHECK(resolve(&r, ARGS("--benchmark", "--benchmark-steps=1", "--benchmark-steps=4294967295",
                           "--seed=1", "--seed=2")) == AV_BENCHMARK_OK);
    CHECK(r.modified && !r.reference && r.steps == UINT32_MAX && r.seed == 2);
    CHECK(resolve(&r, ARGS("--benchmark=full", "--benchmark-steps=80000"))
          == AV_BENCHMARK_STEPS_DENIED);
    CHECK(resolve(&r, ARGS("--seed=2", "--benchmark=custom")) == AV_BENCHMARK_SEED_DENIED);
    CHECK(resolve(&r, ARGS("--benchmark=audio")) == AV_BENCHMARK_OK);
    CHECK(!r.steps && !r.seed && r.reference && !r.modified);
    CHECK(resolve(&r, ARGS("--benchmark=audio", "--benchmark-steps=1"))
          == AV_BENCHMARK_STEPS_DENIED);
    CHECK(resolve(&r, ARGS("--benchmark=audio", "--seed=1")) == AV_BENCHMARK_SEED_DENIED);
}

static void append(void *ctx, const char *text)
{
    char *buf = ctx;
    CHECK(strlen(buf) + strlen(text) < 256);
    strcat(buf, text);
}

static void syntax(void)
{
    av_benchmark_cli request;
    av_cli_args args;
    char *invalid[] = {
        "--benchmark=", "--benchmark==quick", "--benchmark=two words", "--benchmark=quick\t",
        "--benchmark-steps=0", "--benchmark-steps=+1", "--benchmark-steps=-1",
        "--benchmark-steps=1x", "--benchmark-steps=4294967296", "--help=", "--seed=0"
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        CHECK(parse(&args, &request, ARGS("--benchmark", invalid[i], "--benchmark=quick"))
              == AV_CLI_INVALID);
        CHECK(args.error_index == 2);
    }
    CHECK(parse(&args, &request, ARGS("--benchmark-steps")) == AV_CLI_MISSING);
    CHECK(parse(&args, &request, ARGS("--benchmark-steps=")) == AV_CLI_MISSING);
    CHECK(parse(&args, &request, ARGS("--benchmark", "full")) == AV_CLI_UNKNOWN);
    CHECK(parse(&args, &request, ARGS("--seed")) == AV_CLI_MISSING);
    CHECK(parse(&args, &request, ARGS("--help", "--benchmark=")) == AV_CLI_HELP);
    char text[256] = "";
    av_cli_print_help(options, append, text);
    CHECK(strstr(text, "--benchmark[=NAME]  ") && strstr(text, "--benchmark-steps=N  "));
    CHECK(strstr(text, "--help  ") && strstr(text, "--seed=N  ") && !strchr(text, '\001'));
}

static void descriptors(void)
{
    av_benchmark_profile list[] = {profiles[1], profiles[0], {0}};
    av_benchmark_cli request = {.requested = true};
    av_cli_args args = {0};
    av_benchmark_result r;
    CHECK(av_benchmark_resolve(&r, list, &request, &args) == AV_BENCHMARK_OK);
    CHECK(r.profile == list && r.steps == 80000);
    list[1].id = list[0].id;
    CHECK(av_benchmark_resolve(&r, list, &request, &args) == AV_BENCHMARK_BAD_PROFILES);
    list[1] = profiles[0];
    list[1].name = "full";
    CHECK(av_benchmark_resolve(&r, list, &request, &args) == AV_BENCHMARK_BAD_PROFILES);
    list[1].name = "";
    CHECK(av_benchmark_resolve(&r, list, &request, &args) == AV_BENCHMARK_BAD_PROFILES);
    CHECK(av_benchmark_resolve(&r, list + 2, &request, &args) == AV_BENCHMARK_BAD_PROFILES);
}

#ifdef TEST_CONFIG
static av_env_status reader(void *ctx, const char *name, char *dst, size_t capacity)
{
    ++*(int *)ctx;
    const char *value = !strcmp(name, "AgonVec$Aspect") ? "16:9" :
                        !strcmp(name, "AgonVec$Platform") ? "emulator" : NULL;
    if (!value) return AV_ENV_MISSING;
    CHECK(strlen(value) < capacity);
    strcpy(dst, value);
    return AV_ENV_OK;
}

static void integration(void)
{
    const av_config_profile isolated = {0};
    av_benchmark_cli request;
    av_cli_args args;
    av_benchmark_result r;
    av_config c;
    int reads = 0;
    CHECK(parse(&args, &request, ARGS("--benchmark")) == AV_CLI_OK);
    CHECK(av_benchmark_resolve(&r, profiles, &request, &args) == AV_BENCHMARK_OK);
    CHECK(av_config_resolve(&c, &args.config, r.reference ? &isolated : NULL, reader, &reads)
          == AV_CONFIG_OK);
    CHECK(reads == 4 && c.aspect.value == AV_ASPECT_4_3 && c.aspect.origin.status == AV_ENV_SKIPPED);
    CHECK(c.platform.value == AV_PLATFORM_EMULATOR && c.platform.origin.source == AV_SOURCE_ENV);
}
#endif

int main(void)
{
    selection();
    overrides();
    syntax();
    descriptors();
#ifdef TEST_CONFIG
    integration();
#endif
    puts("benchmark: OK");
    return 0;
}
