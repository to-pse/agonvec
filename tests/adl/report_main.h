/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared synthetic consumer, following one statically selected game adapter. */
#include <agonvec/version.h>
#ifdef AGONDEV
#include <agon/mos.h>
#endif
#ifdef REPORT_ENV
#include <agonvec/mos_env.h>
#endif
#ifdef REPORT_GENERATED
#include "report_build.h"
#else
static const av_report_build report_build = {
    .game = {DEMO_VERSION, NULL, NULL}, .agonvec = {AGONVEC_VERSION, NULL, NULL},
    .build_profile = "development"
};
#endif

#ifdef REPORT_PROBE
extern void mark_stack(void);
extern size_t stack_used(void);

static void display_depth(const char *label, size_t depth)
{
    av_csv_writer w;
    char text[16];
    size_t bytes;
    av_csv_begin(&w, text, sizeof text);
    av_csv_uint(&w, depth);
    av_csv_finish(&w, 1, &bytes);
    mos_puts(label, 0, 0);
    mos_puts(text, bytes - 1, 0);
    mos_puts("\r\n", 0, 0);
}
#endif

int main(int argc, char **argv)
{
    char mode = argc > 1 ? argv[1][0] : 0;
    av_config config = {0};
    av_report_env env = {0};
#ifdef REPORT_ENV
    av_config_cli cli = {0};
    av_config_profile profile = {AV_ASPECT_UNSET};
    if (av_config_resolve(&config, &cli, &profile, av_mos_env_read, NULL)) return 1;
    av_report_env_read(&env, av_mos_env_read, NULL);
#else
    config.aspect.value = AV_ASPECT_4_3;
    config.aspect.origin.status = AV_ENV_SKIPPED;
    config.platform.origin.status = config.emulator.origin.status = AV_ENV_MISSING;
    config.host_os.origin.status = config.host_arch.origin.status = AV_ENV_MISSING;
#endif
    av_report_meta meta = {&report_build, &config, &env, NULL};
    av_bcsv_run run = {.profile = PROFILE, .reference = "REFERENCE", .status = AV_BCSV_OK};
    if (mode == 'a') {
        run.status = AV_BCSV_ABORTED;
        run.reason = "USER";
    } else if (mode == 'e' || mode == 'r') {
        run.status = AV_BCSV_ERR;
        run.reason = mode == 'e' ? "SETUP" : "RESULT_TEXT";
    }
    av_bcsv_job job = {
        "/", GAME, STEM, AV_BCSV_HEADER "," EXTENSION "\n",
        &meta, &run, sample, EXTRAS, mode == 'e' ? 1 : ROWS, extra, &mode
    };
    char path[32], work[4096];
    av_csv_result result;
#ifdef REPORT_PROBE
    av_csv_writer w;
    av_csv_begin(&w, work, sizeof work);
    mark_stack();
    if (!av_csv_ratio(&w, (av_csv_u48){UINT32_MAX, UINT16_MAX}, (av_csv_u48){3, 0},
                      65535, 1, true, AV_CSV_NEAREST)) return 1;
    display_depth("ratio: ", stack_used());
    mark_stack();
    if (!av_report_platform_emit(&w, &config)) return 1;
    display_depth("platform: ", stack_used());
    mark_stack();
    if (!av_report_meta_emit(&w, &meta)) return 1;
    display_depth("metadata: ", stack_used());
    mark_stack();
#endif
    av_csv_status status = av_benchmark_csv_save(&job, path, sizeof path, work, sizeof work, &result);
#ifdef REPORT_PROBE
    display_depth(GAME ": ", stack_used());
#endif
    if (mode == 'f' || mode == 'i' || mode == 'h')
        return !(status == AV_CSV_EMIT && result.failed_row == (mode == 'h' ? 1 : 2) &&
                 result.rows_written == result.failed_row - 1 && result.close_attempted);
    if (status != AV_CSV_OK || result.rows_written != job.row_count) return 1;
#ifdef AGONDEV
    mos_puts(path, 0, 0);
    mos_puts("\r\n", 0, 0);
#endif
    return 0;
}
