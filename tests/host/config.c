/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Keep checks enabled in release builds. */
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)
#define FIELD(field, expected, from, state) do { \
    CHECK((field).value == (expected)); \
    CHECK((field).origin.source == (from)); \
    CHECK((field).origin.status == (state)); \
} while (0)

enum { ASPECT, PLATFORM, EMULATOR, OS, ARCH, COUNT };
static const char *const names[COUNT] = {
    "AgonVec$Aspect", "AgonVec$Platform", "AgonVec$Emulator",
    "AgonVec$HostOS", "AgonVec$HostArch"
};
typedef struct {
    const char *text[COUNT];
    unsigned calls[COUNT];
    av_env_status aspect_error;
} fixture;

static av_env_status read_value(void *ctx, const char *name, char *dst, size_t cap)
{
    fixture *f = ctx;
    int i = 0;
    while (i < COUNT && strcmp(name, names[i])) ++i;
    CHECK(i < COUNT);
    ++f->calls[i];
    if (!f->text[i]) return AV_ENV_MISSING;
    if (!*f->text[i]) return AV_ENV_EMPTY;
    size_t n = strlen(f->text[i]);
    if (n >= cap) {
        memcpy(dst, f->text[i], cap);
        return AV_ENV_TOO_LONG;
    }
    memcpy(dst, f->text[i], n + 1);
    /* Even a valid-looking string must be ignored on error. */
    return i == ASPECT ? f->aspect_error : AV_ENV_OK;
}

static void check_calls(const fixture *f, unsigned aspect, unsigned metadata)
{
    CHECK(f->calls[ASPECT] == aspect);
    for (int i = PLATFORM; i < COUNT; ++i) CHECK(f->calls[i] == metadata);
}

static av_env_status unterminated(void *ctx, const char *name, char *dst, size_t cap)
{
    (void)ctx;
    (void)name;
    memset(dst, 'x', cap);
    return AV_ENV_OK;
}

static void snapshots(void)
{
    fixture f = {.text = {"16:9", "emulator", "fab", "linux", "aarch64"}};
    av_config_cli cli = {0};
    av_config a, b;
    CHECK(av_config_resolve(&a, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    check_calls(&f, 1, 1);
    FIELD(a.aspect, AV_ASPECT_16_9, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(a.platform, AV_PLATFORM_EMULATOR, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(a.emulator, AV_EMULATOR_FAB, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(a.host_os, AV_OS_LINUX, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(a.host_arch, AV_ARCH_AARCH64, AV_SOURCE_ENV, AV_ENV_OK);
    CHECK(av_config_resolve(&b, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    check_calls(&f, 2, 2);
    FIELD(b.aspect, AV_ASPECT_16_9, AV_SOURCE_ENV, AV_ENV_OK);
    f.text[ASPECT] = "4:3";
    f.text[PLATFORM] = "hardware";
    f.text[EMULATOR] = NULL;
    f.text[OS] = "windows";
    f.text[ARCH] = "x86_64";
    CHECK(av_config_resolve(&b, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    check_calls(&f, 3, 3);
    FIELD(b.aspect, AV_ASPECT_4_3, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(b.platform, AV_PLATFORM_HARDWARE, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(b.emulator, AV_EMULATOR_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_MISSING);
    FIELD(b.host_os, AV_OS_WINDOWS, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(b.host_arch, AV_ARCH_X86_64, AV_SOURCE_ENV, AV_ENV_OK);
    CHECK(a.aspect.value == AV_ASPECT_16_9 && a.host_os.value == AV_OS_LINUX);
}

static void fallbacks(void)
{
    av_config c;
    av_config_cli cli = {0};
    CHECK(av_config_resolve(&c, &cli, NULL, NULL, NULL) == AV_CONFIG_OK);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, AV_ENV_UNSUPPORTED);
    FIELD(c.platform, AV_PLATFORM_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_UNSUPPORTED);
    FIELD(c.emulator, AV_EMULATOR_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_UNSUPPORTED);
    FIELD(c.host_os, AV_OS_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_UNSUPPORTED);
    FIELD(c.host_arch, AV_ARCH_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_UNSUPPORTED);
    CHECK(av_config_resolve(&c, &cli, NULL, unterminated, NULL) == AV_CONFIG_OK);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, AV_ENV_TOO_LONG);

    fixture f = {.text = {"", NULL, "fab", "windows", NULL}};
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, AV_ENV_EMPTY);
    FIELD(c.platform, AV_PLATFORM_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_MISSING);
    FIELD(c.emulator, AV_EMULATOR_FAB, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(c.host_os, AV_OS_WINDOWS, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(c.host_arch, AV_ARCH_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_MISSING);
    f = (fixture){.text = {"16:9x", "Emulator", "fa", "linux ", "amd64"}};
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, AV_ENV_INVALID);
    FIELD(c.platform, AV_PLATFORM_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_INVALID);
    FIELD(c.emulator, AV_EMULATOR_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_INVALID);
    FIELD(c.host_os, AV_OS_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_INVALID);
    FIELD(c.host_arch, AV_ARCH_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_INVALID);

    f = (fixture){.text = {"16:9-too-long"}};
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, AV_ENV_TOO_LONG);
    FIELD(c.platform, AV_PLATFORM_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_MISSING);
    const av_env_status errors[] = {AV_ENV_TOO_LONG, AV_ENV_BAD_TYPE,
                                    AV_ENV_ERROR, AV_ENV_UNSUPPORTED};
    for (size_t i = 0; i < sizeof errors / sizeof errors[0]; ++i) {
        f = (fixture){.text = {"16:9", "hardware"}, .aspect_error = errors[i]};
        CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
        FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, errors[i]);
        FIELD(c.platform, AV_PLATFORM_HARDWARE, AV_SOURCE_ENV, AV_ENV_OK);
        check_calls(&f, 1, 1);
    }
}

static void explicit_values(void)
{
    fixture f = {.text = {"16:9", "emulator", NULL, "windows", "x86_64"}};
    av_config_cli cli = {.aspect = AV_ASPECT_4_3, .host_os = AV_OS_LINUX};
    av_config c;
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    CHECK(!f.calls[ASPECT] && !f.calls[OS] && f.calls[PLATFORM] == 1 &&
          f.calls[EMULATOR] == 1 && f.calls[ARCH] == 1);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_CLI, AV_ENV_SKIPPED);
    FIELD(c.host_os, AV_OS_LINUX, AV_SOURCE_CLI, AV_ENV_SKIPPED);
    FIELD(c.platform, AV_PLATFORM_EMULATOR, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(c.emulator, AV_EMULATOR_UNKNOWN, AV_SOURCE_DEFAULT, AV_ENV_MISSING);

    memset(f.calls, 0, sizeof f.calls);
    cli = (av_config_cli){.host_arch = 99};
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_BAD_CLI);
    cli = (av_config_cli){.aspect = 99};
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_BAD_CLI);
    cli.aspect = AV_ASPECT_16_9;
    av_config_profile profile = {.aspect = AV_ASPECT_4_3};
    CHECK(av_config_resolve(&c, &cli, &profile, read_value, &f) == AV_CONFIG_CONFLICT);
    profile.aspect = 99;
    CHECK(av_config_resolve(&c, &cli, &profile, read_value, &f) == AV_CONFIG_BAD_PROFILE);
    check_calls(&f, 0, 0);
    FIELD(c.aspect, AV_ASPECT_4_3, AV_SOURCE_CLI, AV_ENV_SKIPPED);

    cli = (av_config_cli){AV_ASPECT_16_9, AV_PLATFORM_HARDWARE, AV_EMULATOR_FAB,
                          AV_OS_LINUX, AV_ARCH_AARCH64};
    CHECK(av_config_resolve(&c, &cli, NULL, read_value, &f) == AV_CONFIG_OK);
    check_calls(&f, 0, 0);
    FIELD(c.platform, AV_PLATFORM_HARDWARE, AV_SOURCE_CLI, AV_ENV_SKIPPED);
    FIELD(c.emulator, AV_EMULATOR_FAB, AV_SOURCE_CLI, AV_ENV_SKIPPED);
    FIELD(c.host_arch, AV_ARCH_AARCH64, AV_SOURCE_CLI, AV_ENV_SKIPPED);
}

static void references(void)
{
    fixture f = {.text = {"4:3", "hardware"}};
    fixture g = {.text = {"16:9", "emulator", "fab", "linux", "aarch64"}};
    av_config_profile profile = {.aspect = AV_ASPECT_16_9};
    av_config_cli cli = {0};
    av_config a, b;
    CHECK(av_config_resolve(&a, &cli, &profile, read_value, &f) == AV_CONFIG_OK);
    CHECK(av_config_resolve(&b, &cli, &profile, read_value, &g) == AV_CONFIG_OK);
    check_calls(&f, 0, 1);
    check_calls(&g, 0, 1);
    FIELD(a.aspect, AV_ASPECT_16_9, AV_SOURCE_PROFILE, AV_ENV_SKIPPED);
    FIELD(b.aspect, AV_ASPECT_16_9, AV_SOURCE_PROFILE, AV_ENV_SKIPPED);
    FIELD(a.platform, AV_PLATFORM_HARDWARE, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(b.platform, AV_PLATFORM_EMULATOR, AV_SOURCE_ENV, AV_ENV_OK);
    FIELD(b.emulator, AV_EMULATOR_FAB, AV_SOURCE_ENV, AV_ENV_OK);
    cli.aspect = AV_ASPECT_16_9;
    CHECK(av_config_resolve(&a, &cli, &profile, read_value, &f) == AV_CONFIG_OK);
    FIELD(a.aspect, AV_ASPECT_16_9, AV_SOURCE_PROFILE, AV_ENV_SKIPPED);
    profile.aspect = AV_ASPECT_UNSET;
    CHECK(av_config_resolve(&a, &cli, &profile, read_value, &f) == AV_CONFIG_OK);
    FIELD(a.aspect, AV_ASPECT_16_9, AV_SOURCE_CLI, AV_ENV_SKIPPED);
    cli.aspect = AV_ASPECT_UNSET;
    CHECK(av_config_resolve(&b, &cli, &profile, read_value, &g) == AV_CONFIG_OK);
    FIELD(b.aspect, AV_ASPECT_4_3, AV_SOURCE_DEFAULT, AV_ENV_SKIPPED);
    check_calls(&f, 0, 3);
    check_calls(&g, 0, 2);
}

int main(void)
{
    snapshots();
    fallbacks();
    explicit_values();
    references();
    puts("config: OK");
    return 0;
}
