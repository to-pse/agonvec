/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark_csv.h>

#define GAME "AGONOIDS"
#define DEMO_VERSION "0.2.1"
#define STEM "agonoids-bench-v2"
#define PROFILE "w10"
#define ROWS 1
#define EXTRAS 37
#define EXTENSION \
    "ao_selection,ao_kernel,ao_mode,ao_start_wave_req,ao_start_wave,ao_lives_req,ao_lives," \
    "ao_auto_timing_req,ao_auto_timing,ao_ufo_req,ao_ufo,ao_damping_req,ao_damping," \
    "ao_hyperspace_req,ao_hyperspace,ao_step_ticks,ao_catchup_max,ao_game_overs,ao_controller," \
    "ao_short_run,ao_dt0,ao_dt1,ao_dt2,ao_dt3,ao_dt4,ao_dt5,ao_dt6,ao_dt7,ao_dt8,ao_dt9," \
    "ao_dt10,ao_dt11,ao_dt12,ao_dt13,ao_dt14,ao_dt15,ao_dt16plus"

static bool sample(const void *ctx, uint8_t index, av_bcsv_row *r)
{
    (void)ctx;
    (void)index;
    r->status = AV_BCSV_OK;
    r->seed = 4242;
    r->seed_mode = "FIXED";
    r->step_budget = r->steps = (av_bcsv_number){3600, true};
    r->aspect_render = AV_ASPECT_4_3;
    r->sound = r->diag = r->highscore = AV_BCSV_OFF;
    r->autopilot = "FULL";
    r->renderer = "AO_VECTOR";
    r->ack = "NONE";
    r->frames = (av_bcsv_count){{1800, 0}, true};
    r->frame_basis = "submitted";
    r->ticks = (av_bcsv_count){{7201, 0}, true};
    r->fps_round = AV_CSV_FLOOR;
    r->fps_min = (av_bcsv_number){297, true};
    r->fps_max = (av_bcsv_number){300, true};
    r->fps_decimals = 1;
    r->window_rule = "elapsed_ge";
    r->window_ticks = 120;
    r->window_count = 60;
    r->end_hash_kind = "ao_fnv1a32_le913_v1";
    r->end_hash = (av_bcsv_number){0x1b78125cUL, true};
    return true;
}

static bool extra(av_csv_writer *w, const void *ctx, uint8_t index)
{
    (void)ctx;
    (void)index;
    if (!av_csv_token(w, "named", 5) || !av_csv_token(w, "ADL", 3) ||
        !av_csv_uint(w, 129) || !av_csv_empty(w) || !av_csv_uint(w, 10) ||
        !av_csv_empty(w) || !av_csv_uint(w, 3) ||
        !av_csv_empty(w) || !av_csv_token(w, "FAST", 4)) return false;
    for (unsigned i = 0; i < 3; ++i)
        if (!av_csv_empty(w) || !av_csv_token(w, "ON", 2)) return false;
    if (!av_csv_uint(w, 2) || !av_csv_uint(w, 8) || !av_csv_uint(w, 0) ||
        !av_csv_token(w, "COMPLETE", 8) || !av_csv_uint(w, 0)) return false;
    for (unsigned i = 0; i <= 16; ++i)
        if (!av_csv_uint(w, i == 4 ? 1799 : i == 5 ? 1 : 0)) return false;
    return true;
}

#include "report_main.h"
