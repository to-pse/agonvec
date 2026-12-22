/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/report_platform.h>

const char *av_report_platform_token(av_platform v)
{
    return v == AV_PLATFORM_HARDWARE ? "hardware" : v == AV_PLATFORM_EMULATOR ? "emulator" : NULL;
}

const char *av_report_emulator_token(av_emulator v)
{
    return v == AV_EMULATOR_FAB ? "fab" : NULL;
}

const char *av_report_os_token(av_host_os v)
{
    return v == AV_OS_LINUX ? "linux" : v == AV_OS_WINDOWS ? "windows" : NULL;
}

const char *av_report_arch_token(av_host_arch v)
{
    return v == AV_ARCH_AARCH64 ? "aarch64" : v == AV_ARCH_X86_64 ? "x86_64" : NULL;
}

static bool optional(av_csv_writer *w, const char *s)
{
    return s ? av_csv_token(w, s, 32) : av_csv_empty(w);
}

bool av_report_platform_emit(av_csv_writer *w, const av_config *c)
{
    return c && optional(w, av_report_platform_token(c->platform.value)) &&
           optional(w, av_report_emulator_token(c->emulator.value)) &&
           optional(w, av_report_os_token(c->host_os.value)) &&
           optional(w, av_report_arch_token(c->host_arch.value));
}
