/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/report_meta.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

#ifdef TEST_META
static unsigned reads;
static av_env_status reader(void *ctx, const char *name, char *out, size_t cap)
{
    ++reads;
    CHECK(cap == 33);
    if (ctx) {
        memset(out, 'a', cap);
        if (!strcmp(name, "AgonVec$MOSVersion")) return AV_ENV_TOO_LONG;
        if (!strcmp(name, "AgonVec$VDPVersion")) return AV_ENV_BAD_TYPE;
        if (!strcmp(name, "AgonVec$EmulatorVersion")) return AV_ENV_ERROR;
        return AV_ENV_OK; /* missing NUL */
    }
    if (!strcmp(name, "AgonVec$MOSVersion")) strcpy(out, "3.0.2");
    else if (!strcmp(name, "AgonVec$VDPVersion")) strcpy(out, "bad value");
    else if (!strcmp(name, "AgonVec$EmulatorVersion")) return AV_ENV_MISSING;
    else if (!strcmp(name, "AgonVec$HardwareID")) strcpy(out, "0123456789abcdef0123456789abcdef");
    else abort();
    return AV_ENV_OK;
}
#endif

int main(void)
{
    av_csv_writer w;
    size_t n;
    char buf[1024];
    av_config c = {0};
    c.platform.value = AV_PLATFORM_EMULATOR;
    c.host_os.value = AV_OS_LINUX;
    c.host_arch.value = AV_ARCH_X86_64;
    CHECK(av_csv_begin(&w, buf, sizeof buf) && av_report_platform_emit(&w, &c));
    CHECK(av_csv_finish(&w, 4, &n) && !strcmp(buf, "emulator,,linux,x86_64\n"));
#ifdef TEST_META
    c.platform.origin = (av_origin){AV_SOURCE_CLI, AV_ENV_SKIPPED};
    c.emulator.origin.status = AV_ENV_INVALID;
    c.host_os.origin.source = c.host_arch.origin.source = AV_SOURCE_ENV;
    av_report_env env;
    av_report_env_read(&env, reader, NULL);
    av_report_build b = {.game = {"1", "0123456789012345678901234567890123456789", "1"},
                         .binary_bytes = 9999};
    av_report_meta meta = {&b, &c, &env, "2026-01-01T22:15:00Z"};
    CHECK(av_csv_begin(&w, buf, sizeof buf) && av_report_meta_emit(&w, &meta));
    CHECK(av_csv_finish(&w, 32, &n) && reads == 4);
    CHECK(!strcmp(buf, "1,0123456789012345678901234567890123456789,1,,,,,,,,,,,,,,,,9999,"
                       "emulator,,,linux,x86_64,3.0.2,,0123456789abcdef0123456789abcdef,"
                       "2026-01-01T22:15:00Z,CLI:SKIPPED,DEFAULT:INVALID,ENV:OK,ENV:OK\n"));
    av_report_env_read(&env, reader, &c);
    CHECK(!*env.mos && !*env.vdp && !*env.emulator && !*env.hardware && reads == 8);
    av_report_env_read(&env, NULL, NULL);
    CHECK(!*env.mos && !*env.vdp && !*env.emulator && !*env.hardware);
    b.build_id = "abc";
    CHECK(av_csv_begin(&w, buf, sizeof buf) && !av_report_meta_emit(&w, &meta));
    b.build_id = NULL;
    b.game.dirty = "2";
    CHECK(!av_report_meta_emit(&w, &meta));
#endif
    puts("report metadata: OK");
    return 0;
}
