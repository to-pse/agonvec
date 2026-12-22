/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/report_meta.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

#ifdef TEST_META
/* Bound the two schema-2 rows even when fields cannot all peak together.
 * Use real metadata, and fill the remaining columns to their byte budgets. */
static bool fill(av_csv_writer *w, size_t width)
{
    static const char token[] = "0123456789abcdef0123456789abcdef";
    return av_csv_token(w, token + 32 - width, width);
}

static bool row(av_csv_writer *w, const av_report_meta *meta, bool ao)
{
    static const uint8_t rest[] = { /* core fields 37..89 */
        32,9,7,32,7,32, 5,5,8,10,10,10,4,4,19,4, 3,5,5,5,3,5,3,5,32,32,
        15,9,15,3,19,11,11,9,11,10,10, 15,15,10,15,15,10,15,15,10,
        10,10,10,10,10,32,10
    };
    if (!fill(w, 1) || !fill(w, 3) || !fill(w, 3) || !fill(w, 32) ||
        !av_report_meta_emit(w, meta)) return false;
    for (size_t i = 0; i < sizeof rest; ++i)
        if (!fill(w, rest[i])) return false;
    /* One-based extension indices. Budget U48 even for narrower integers,
     * 32 for tokens/switches and signed D1 for az_reduction_pct. */
    for (unsigned i = 1; i <= (ao ? 37 : 82); ++i) {
        bool text = ao ? i <= 2 || (i >= 8 && i <= 15) || i == 19
                       : i <= 5 || (i >= 10 && i <= 19) || i == 76;
        if (!fill(w, text ? 32 : (!ao && i == 49 ? 23 : 15))) return false;
    }
    return true;
}

static void limits(void)
{
    const char token[] = "0123456789abcdef0123456789abcdef";
    const char hex[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    char flags[770], buf[AV_CSV_LINE_MAX + 2];
    av_report_component part = {token, hex, "1"};
    av_report_build b = {part, part, part, part, token, hex, "development", token,
                         flags, hex, UINT32_MAX};
    av_config c = {0};
    c.platform.value = AV_PLATFORM_EMULATOR;
    c.emulator.value = AV_EMULATOR_FAB;
    c.host_os.value = AV_OS_WINDOWS;
    c.host_arch.value = AV_ARCH_AARCH64;
    c.platform.origin = c.emulator.origin = c.host_os.origin = c.host_arch.origin =
        (av_origin){AV_SOURCE_DEFAULT, AV_ENV_UNSUPPORTED};
    av_report_env env;
    strcpy(env.mos, token);
    strcpy(env.vdp, token);
    strcpy(env.emulator, token);
    strcpy(env.hardware, token);
    av_report_meta meta = {&b, &c, &env, "2026-01-01T22:15:00Z"};
    av_csv_writer w;
    size_t n;
    CHECK(AV_REPORT_BUILD_FLAGS_MAX == 768);
    const size_t lengths[] = {384, 385, 768, 769};
    for (size_t i = 0; i < sizeof lengths / sizeof *lengths; ++i) {
        size_t len = lengths[i];
        memset(flags, 'x', len);
        flags[len] = 0;
        for (int ao = 0; ao <= 1; ++ao) {
            size_t bytes = (ao ? 3156 : 3969) - 768 + len;
            unsigned fields = ao ? 126 : 171;
            CHECK(bytes + 1 <= AV_CSV_LINE_MAX + 1);
            CHECK(av_csv_begin(&w, buf, bytes + 1));
            if (len == 769) {
                CHECK(!row(&w, &meta, ao) && w.error == AV_CSV_TOKEN);
                CHECK(!av_csv_finish(&w, fields, &n) && !n);
                continue;
            }
            CHECK(row(&w, &meta, ao) && av_csv_finish(&w, fields, &n));
            CHECK(n == bytes && buf[n - 1] == '\n' && !buf[n]);
            const char *p = strstr(buf, flags);
            CHECK(p && p > buf && p[-1] == ',' && p[len] == ',' && !strncmp(p + len + 1, hex, 64));
            buf[bytes] = '!';
            CHECK(av_csv_begin(&w, buf, bytes) && !row(&w, &meta, ao));
            CHECK(w.error == AV_CSV_SPACE && !av_csv_finish(&w, fields, &n) && !n);
            CHECK(buf[bytes] == '!');
        }
    }
    flags[767] = ',';
    flags[768] = 0;
    CHECK(av_csv_begin(&w, buf, sizeof buf) && !av_report_meta_emit(&w, &meta));
    CHECK(w.error == AV_CSV_TOKEN);
}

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
    limits();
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
