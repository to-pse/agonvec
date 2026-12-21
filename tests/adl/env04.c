/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/config.h>
#include <agonvec/mos_env.h>
#include <agon/mos.h>
#include <string.h>

static const char *const statuses[] = {
    "OK", "MISSING", "EMPTY", "TOO_LONG", "BAD_TYPE", "UNSUPPORTED",
    "ERROR", "INVALID", "SKIPPED"
};
static const char *const sources[] = {"DEFAULT", "ENV", "CLI", "PROFILE"};

static void field(const char *label, const char *value, const av_origin *origin)
{
    mos_putstring(label);
    mos_putstring(value);
    mos_putstring(" ");
    mos_putstring(sources[origin->source]);
    mos_putstring("/");
    mos_putstring(statuses[origin->status]);
    mos_putstring("\r\n");
}

/* Fixture mode: test the target ABI and adjacent bytes with real MOS writes. */
static int check(const char *name, size_t cap, av_env_status expected, const char *text)
{
    unsigned char data[26];
    memset(data, 0xA5, sizeof data);
    char *dst = (char *)data + 1;
    av_env_status result = av_mos_env_read(NULL, name, dst, cap);
    if (result != expected || data[0] != 0xA5 || data[cap + 1] != 0xA5 ||
        (cap && (strlen(text) >= cap || memcmp(dst, text, strlen(text) + 1)))) {
        mos_putstring("FAIL ");
        mos_putstring(name);
        mos_putstring(" ");
        mos_putstring(statuses[result]);
        mos_putstring("\r\n");
        return 1;
    }
    return 0;
}

static void bounds(void)
{
    int failures = 0;
    failures += check("Check$Text", 0, AV_ENV_ERROR, "");
    failures += check("Check$Tiny", 1, AV_ENV_TOO_LONG, "");
    failures += check("Check$Tiny", 2, AV_ENV_OK, "x");
    failures += check("Check$Int", 1, AV_ENV_BAD_TYPE, "");
    failures += check("Check$Int", 2, AV_ENV_BAD_TYPE, "");
    failures += check("Check$Int", 3, AV_ENV_BAD_TYPE, "");
    failures += check("Check$Macro", 5, AV_ENV_BAD_TYPE, "");
    failures += check("Check$Empty", 1, AV_ENV_EMPTY, "");
    failures += check("Check$Text", 3, AV_ENV_TOO_LONG, "");
    failures += check("Check$Text", 4, AV_ENV_TOO_LONG, "");
    failures += check("CHECK$TEXT", 5, AV_ENV_OK, "16:9");
    failures += check("Check$Wide", 24, AV_ENV_OK, "0123456789abcdefghij");
    failures += check("Check$*", 8, AV_ENV_ERROR, "");
    failures += check("Check$Tex#", 8, AV_ENV_ERROR, "");
    failures += check("Check$Text", 5, AV_ENV_OK, "16:9");
    mos_putstring(failures ? "bounds: FAIL\r\n" : "bounds: OK\r\n");
}

int main(int argc, char **argv)
{
    static const char *const aspects[] = {"-", "4:3", "16:9"};
    static const char *const platforms[] = {"unknown", "hardware", "emulator"};
    static const char *const emulators[] = {"unknown", "fab"};
    static const char *const systems[] = {"unknown", "linux", "windows"};
    static const char *const architectures[] = {"unknown", "aarch64", "x86_64"};
    av_config_cli cli = {0};
    const av_config_profile reference = {AV_ASPECT_4_3};
    const av_config_profile *profile = NULL;
    av_config c;

    if (argc == 2 && !strcmp(argv[1], "bounds")) {
        bounds();
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "ref"))
        profile = &reference;
    else if (argc == 3 && !strcmp(argv[1], "--aspect") && !strcmp(argv[2], "4:3"))
        cli.aspect = AV_ASPECT_4_3;
    else if (argc != 1) {
        mos_putstring("RUNBIN env04.bin [--aspect 4:3 | ref | bounds]\r\n");
        return 0;
    }

    if (av_config_resolve(&c, &cli, profile, av_mos_env_read, NULL) != AV_CONFIG_OK) {
        mos_putstring("resolve: FAIL\r\n");
        return 0;
    }
    field("Aspect=", aspects[c.aspect.value], &c.aspect.origin);
    field("Platform=", platforms[c.platform.value], &c.platform.origin);
    field("Emulator=", emulators[c.emulator.value], &c.emulator.origin);
    field("HostOS=", systems[c.host_os.value], &c.host_os.origin);
    field("HostArch=", architectures[c.host_arch.value], &c.host_arch.origin);
    return 0;
}
