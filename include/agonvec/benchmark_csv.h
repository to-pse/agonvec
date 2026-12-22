/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_BENCHMARK_CSV_H
#define AGONVEC_BENCHMARK_CSV_H

#ifndef AGONVEC_BENCHMARK_CSV
#error "Select benchmark_csv with CONFIG=development"
#endif

#include <agonvec/csv_wide.h>
#include <agonvec/report_meta.h>

#define AV_BCSV_CORE_FIELDS 89
#define AV_BCSV_HEADER \
    "schema,row_index,row_count,game," AV_REPORT_META_HEADER "," \
    "profile,reference,run_status,run_reason,status,reason," \
    "seed_req,seed,seed_mode,steps_req,step_budget,steps,aspect_req,aspect_config,aspect_origin,aspect_render," \
    "sound_req,sound,auto_req,auto,diag_req,diag,highscore_req,highscore,renderer,ack," \
    "frames,frame_basis,ticks,tick_hz,fps,fps_min,fps_max,fps_rule,window_rule,window_ticks,window_count," \
    "total_sum,total_avg,total_max,geometry_sum,geometry_avg,geometry_max,audio_sum,audio_avg,audio_max," \
    "init_ticks,renderer_init_ticks,renderer_upload_bytes,sound_init_ticks,sound_upload_bytes,end_hash_kind,end_hash"

typedef enum { AV_BCSV_UNKNOWN, AV_BCSV_OFF, AV_BCSV_ON, AV_BCSV_MIXED } av_bcsv_switch;
typedef enum { AV_BCSV_UNSET, AV_BCSV_OK, AV_BCSV_ERR, AV_BCSV_ABORTED } av_bcsv_status;
typedef struct { uint32_t value; bool present; } av_bcsv_number;
typedef struct { av_csv_u48 value; bool present; } av_bcsv_count;
typedef struct { av_bcsv_count sum; av_bcsv_number max; } av_bcsv_traffic;

typedef struct {
    const char *profile, *reference;
    av_bcsv_status status;
    const char *reason;
    uint16_t seed_req; /* zero means omitted */
    av_bcsv_number steps_req;
    av_aspect aspect_req;
    av_bcsv_switch sound_req, diag_req, highscore_req;
    const char *auto_req;
} av_bcsv_run;

/* Zeroed before sample. Set presence even for measured zeroes. */
typedef struct {
    av_bcsv_status status;
    const char *reason;
    uint16_t seed;
    bool seed_mixed;
    const char *seed_mode; /* NULL if absent; an effective seed can be zero. */
    av_bcsv_number step_budget, steps;
    av_aspect aspect_render;
    av_bcsv_switch sound, diag, highscore;
    const char *autopilot, *renderer, *ack;
    av_bcsv_count frames, ticks;
    const char *frame_basis;
    av_csv_round fps_round;
    av_bcsv_number fps_min, fps_max;
    uint8_t fps_decimals; /* 0: integer extrema, 1: stored in tenths */
    const char *window_rule; /* NULL omits both window numbers */
    uint32_t window_ticks, window_count;
    av_bcsv_traffic total, geometry, audio;
    av_bcsv_number init_ticks, renderer_init_ticks, renderer_upload_bytes;
    av_bcsv_number sound_init_ticks, sound_upload_bytes;
    const char *end_hash_kind;
    av_bcsv_number end_hash;
} av_bcsv_row;

typedef bool (*av_bcsv_sample)(const void *ctx, uint8_t index, av_bcsv_row *row);
typedef struct {
    const char *directory, *game, *stem, *header;
    const av_report_meta *meta;
    const av_bcsv_run *run;
    av_bcsv_sample sample;
    uint8_t extra_fields, row_count;
    av_csv_emit extra;
    const void *ctx;
} av_bcsv_job;

av_csv_status av_benchmark_csv_save(const av_bcsv_job *job, char *path, size_t path_cap,
                                    char *work, size_t capacity, av_csv_result *out);

#endif
