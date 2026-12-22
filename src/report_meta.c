/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/report_meta.h>
#include <string.h>

static void declaration(char *dst, const char *name, av_env_read read, void *ctx)
{
    /* Check termination even when a faulty reader reports success. */
    memset(dst, '?', 33);
    char scratch[34];
    av_csv_writer w;
    av_csv_begin(&w, scratch, sizeof scratch);
    if (!read || read(ctx, name, dst, 33) != AV_ENV_OK || !av_csv_token(&w, dst, 32))
        dst[0] = 0;
}

void av_report_env_read(av_report_env *out, av_env_read read, void *ctx)
{
    declaration(out->mos, "AgonVec$MOSVersion", read, ctx);
    declaration(out->vdp, "AgonVec$VDPVersion", read, ctx);
    declaration(out->emulator, "AgonVec$EmulatorVersion", read, ctx);
    declaration(out->hardware, "AgonVec$HardwareID", read, ctx);
}

bool av_report_origin_emit(av_csv_writer *w, const av_origin *origin)
{
    static const char *const source[] = {"DEFAULT", "ENV", "CLI", "PROFILE"};
    static const char *const status[] = {
        "OK", "MISSING", "EMPTY", "TOO_LONG", "BAD_TYPE", "UNSUPPORTED", "ERROR", "INVALID", "SKIPPED"
    };
    if ((unsigned)origin->source > AV_SOURCE_PROFILE || (unsigned)origin->status > AV_ENV_SKIPPED)
        return false;
    char text[20];
    const char *a = source[origin->source], *b = status[origin->status];
    size_t n = strlen(a);
    memcpy(text, a, n);
    text[n++] = ':';
    memcpy(text + n, b, strlen(b) + 1);
    return av_csv_token(w, text, sizeof text - 1);
}

static bool optional(av_csv_writer *w, const char *s, size_t max)
{
    return s && *s ? av_csv_token(w, s, max) : av_csv_empty(w);
}

static bool hex_id(const char *s, bool git)
{
    if (!s) return true;
    size_t n = 0;
    while (s[n]) {
        char c = s[n++];
        if (n > 64 || !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return n == 64 || (git && n == 40);
}

static bool component(av_csv_writer *w, const av_report_component *c)
{
    if (!hex_id(c->commit, true) ||
        (c->dirty && ((c->dirty[0] != '0' && c->dirty[0] != '1') || c->dirty[1])))
        return false;
    return optional(w, c->version, 32) && optional(w, c->commit, 64) && optional(w, c->dirty, 1);
}

static bool utc(const char *s)
{
    const char *pattern = "0000-00-00T00:00:00Z";
    for (; *pattern; ++pattern, ++s) {
        if (*pattern == '0' ? (*s < '0' || *s > '9') : *s != *pattern) return false;
    }
    return !*s;
}

bool av_report_meta_emit(av_csv_writer *w, const av_report_meta *m)
{
    if (!m || !m->config || !m->build) return false;
    const av_report_build *b = m->build;
    const av_config *c = m->config;
    const av_report_env *e = m->env;
    if (!hex_id(b->build_id, false) || (m->run_utc && !utc(m->run_utc))) return false;
    return component(w, &b->game) && component(w, &b->agonvec) &&
           component(w, &b->runtime) && component(w, &b->ez80math) &&
           optional(w, b->agondev_version, 32) && optional(w, b->compiler_version, 64) &&
           optional(w, b->build_profile, 32) && optional(w, b->optimization, 32) &&
           optional(w, b->build_flags, AV_REPORT_BUILD_FLAGS_MAX) && optional(w, b->build_id, 64) &&
           (b->binary_bytes ? av_csv_uint(w, b->binary_bytes) : av_csv_empty(w)) &&
           optional(w, av_report_platform_token(c->platform.value), 32) &&
           optional(w, av_report_emulator_token(c->emulator.value), 32) &&
           optional(w, e ? e->emulator : NULL, 32) &&
           optional(w, av_report_os_token(c->host_os.value), 32) &&
           optional(w, av_report_arch_token(c->host_arch.value), 32) &&
           optional(w, e ? e->mos : NULL, 32) && optional(w, e ? e->vdp : NULL, 32) &&
           optional(w, e ? e->hardware : NULL, 32) && optional(w, m->run_utc, 20) &&
           av_report_origin_emit(w, &c->platform.origin) &&
           av_report_origin_emit(w, &c->emulator.origin) &&
           av_report_origin_emit(w, &c->host_os.origin) &&
           av_report_origin_emit(w, &c->host_arch.origin);
}
