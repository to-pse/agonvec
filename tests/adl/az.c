/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark_csv.h>

#define GAME "AGONZONE"
#define DEMO_VERSION "0.2.0"
#define STEM "agonzone-bench-v2"
#define PROFILE "motor"
#define ROWS 2
#define EXTRAS 82
#define EXTENSION \
    "az_build,az_profile,az_scene,az_variant,az_order,az_leg,az_radius,az_fade,az_starts,az_sound_mode," \
    "az_demo_sound_req,az_demo_sound,az_statistics_req,az_statistics,az_report_req,az_report,az_input," \
    "az_renderer_req,az_ack_req,az_warmup_ticks,az_warmup_frames,az_target_ticks,az_target_frames,az_steps_per_frame," \
    "az_lt15,az_lt20,az_lt25,az_ge25,az_longest_ticks,az_slow_run,az_gp_errors," \
    "az_sim_ticks,az_input_ticks,az_geom_ticks,az_geom_tx_ticks,az_hud_ticks,az_hud_tx_ticks,az_fence_ticks," \
    "az_admin_ticks,az_report_ticks,az_loop_ticks,az_wait_ticks,az_ready,az_blocked,az_audio_tx_ticks," \
    "az_logical_sum,az_logical_avg,az_logical_max,az_reduction_pct,az_objects,az_vertices,az_lines,az_direct," \
    "az_resident,az_fallback,az_model_bytes,az_model_vertices,az_model_lines,az_model_peak,az_bg_bytes,az_bg_logical," \
    "az_world_init_ticks,az_cells,az_base_ticks,az_axis_ticks,az_diag_ticks,az_life_ticks," \
    "az_base_max,az_axis_max,az_diag_max,az_life_max," \
    "az_geometry_hash,az_state_hash,az_motion_hash,az_input_hash,az_signature_set," \
    "az_tank_direct,az_tank_resident,az_missile_direct,az_missile_resident,az_saucer_direct,az_saucer_resident"

/* ctx selects a synthetic failure, independent of file status. */
static bool sample(const void *ctx, uint8_t index, av_bcsv_row *r)
{
    char mode = *(const char *)ctx;
    if (mode == 'f' && index == 2) return false;
    if (mode == 'i' && index == 2) return true;
    r->status = AV_BCSV_OK;
    if (mode == 'e') {
        r->status = AV_BCSV_ERR;
        r->reason = "SETUP";
        return true;
    }
    if (index == 2 && mode == 'a') {
        r->status = AV_BCSV_ABORTED;
        r->reason = "USER";
    }
    if (mode == 'm') {
        r->seed_mixed = true;
        r->seed_mode = "VARIABLE";
    }
    if (mode == 'z') r->seed_mode = "FIXTURE";
    r->step_budget = r->steps = (av_bcsv_number){1024, true};
    r->aspect_render = AV_ASPECT_4_3;
    r->sound = index == 1 ? AV_BCSV_OFF : AV_BCSV_ON;
    r->diag = r->highscore = AV_BCSV_OFF;
    r->autopilot = "OFF";
    r->renderer = "FULL-P";
    r->ack = "D";
    r->frames = (av_bcsv_count){{256, 0}, true};
    r->frame_basis = "confirmed";
    r->ticks = (av_bcsv_count){{1000, 0}, true};
    r->fps_round = AV_CSV_NEAREST;
    r->total.sum = (av_bcsv_count){{30080, 0}, true};
    r->geometry.sum = (av_bcsv_count){{28800, 0}, true};
    r->audio.sum.present = true;
    if (index == 1) {
        r->renderer_init_ticks = (av_bcsv_number){6, true};
        r->renderer_upload_bytes = (av_bcsv_number){512, true};
        r->sound_init_ticks = (av_bcsv_number){3, true};
        r->sound_upload_bytes = (av_bcsv_number){17, true};
    }
    if (mode == 'h') r->end_hash.present = true;
    if (mode == 'z') r->frames.value.lo = r->ticks.value.lo = 0;
    return true;
}

static bool blanks(av_csv_writer *w, unsigned n)
{
    while (n--) if (!av_csv_empty(w)) return false;
    return true;
}

static bool extra(av_csv_writer *w, const void *ctx, uint8_t index)
{
    char mode = *(const char *)ctx;
    if (!av_csv_token(w, "0.2.0-signed12", 32) || !av_csv_token(w, "sound", 5) ||
        !av_csv_token(w, "SOUND", 5) || !av_csv_token(w, index == 1 ? "OFF" : "MOTOR", 5) ||
        !av_csv_token(w, "forward", 7) || !av_csv_uint(w, index) || !blanks(w, 3)) return false;
    if (mode == 'e') return blanks(w, EXTRAS - 9);
    if (!(index == 1 ? av_csv_empty(w) : av_csv_token(w, mode == 'm' ? "PCM" : "SYNTH", 5)) ||
        !av_csv_empty(w) || !av_csv_token(w, "OFF", 3) ||
        !av_csv_empty(w) || !av_csv_token(w, "ON", 2) ||
        !av_csv_empty(w) || !av_csv_token(w, "OFF", 3) ||
        !av_csv_token(w, "FIXTURE", 7) || !blanks(w, 3) || !av_csv_uint(w, 8) ||
        !av_csv_empty(w) || !av_csv_uint(w, 256) || !av_csv_uint(w, 4) || !blanks(w, 6)) return false;
    /* GP errors, sim, nine phases totalling 1000, wait, ready, blocked, audio. */
    static const uint16_t times[] = {0, 80, 100, 200, 300, 70, 50, 180, 40, 20, 40, 11, 250, 6, 0};
    for (unsigned i = 0; i < sizeof times / sizeof *times; ++i)
        if (!av_csv_uint(w, times[i])) return false;
    av_csv_u48 logical = {25600, 0};
    return av_csv_wide(w, logical) &&
           av_csv_ratio(w, logical, (av_csv_u48){256, 0}, 1, 0, false, AV_CSV_NEAREST) &&
           av_csv_empty(w) &&
           av_csv_ratio(w, (av_csv_u48){3200, 0}, logical, 100, 1, true, AV_CSV_NEAREST) &&
           av_csv_uint(w, 512) && av_csv_uint(w, 4096) && av_csv_uint(w, 2048) &&
           av_csv_uint(w, 256) && av_csv_uint(w, 256) && av_csv_uint(w, 0) &&
           blanks(w, 17) && av_csv_uint(w, 4294967295UL) && blanks(w, 2) &&
           av_csv_token(w, "az_suite_v1", 32) && blanks(w, 6);
}

#include "report_main.h"
