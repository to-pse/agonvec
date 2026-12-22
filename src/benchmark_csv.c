/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/benchmark_csv.h>
#include <string.h>

static bool token(av_csv_writer *w, const char *s)
{
    return s ? av_csv_token(w, s, 32) : av_csv_empty(w);
}

static bool number(av_csv_writer *w, const av_bcsv_number *n)
{
    return n->present ? av_csv_uint(w, n->value) : av_csv_empty(w);
}

static bool count(av_csv_writer *w, const av_bcsv_count *n)
{
    return n->present ? av_csv_wide(w, n->value) : av_csv_empty(w);
}

static bool state(av_csv_writer *w, av_bcsv_status status, const char *reason)
{
    static const char *const names[] = {NULL, "OK", "ERR", "ABORTED"};
    return status >= AV_BCSV_OK && status <= AV_BCSV_ABORTED &&
           (status == AV_BCSV_OK) == (reason == NULL) &&
           token(w, names[status]) && token(w, reason);
}

static bool option(av_csv_writer *w, av_bcsv_switch v, bool request)
{
    static const char *const values[] = {NULL, "OFF", "ON", "MIXED"};
    return (unsigned)v <= (request ? AV_BCSV_ON : AV_BCSV_MIXED) && token(w, values[v]);
}

static bool aspect(av_csv_writer *w, av_aspect v)
{
    static const char *const values[] = {NULL, "4:3", "16:9"};
    return (unsigned)v <= AV_ASPECT_16_9 && token(w, values[v]);
}

static bool equal(const char *s, const char *value)
{
    return s && !strcmp(s, value);
}

static bool autopilot(av_csv_writer *w, const char *s, bool request)
{
    return (!s || equal(s, "OFF") || equal(s, "EVADE") || equal(s, "FIRE") ||
            equal(s, "FULL") || (!request && equal(s, "MIXED"))) && token(w, s);
}

static bool settings(av_csv_writer *w, const av_bcsv_run *run, const av_config *c,
                     const av_bcsv_row *r)
{
    if ((r->seed_mixed && r->seed) || (!r->seed_mode && (r->seed || r->seed_mixed)) ||
        (r->seed_mode && !equal(r->seed_mode, "FIXED") && !equal(r->seed_mode, "FIXTURE") &&
         !equal(r->seed_mode, "VARIABLE"))) return false;
    return (run->seed_req ? av_csv_uint(w, run->seed_req) : av_csv_empty(w)) &&
           (r->seed_mixed ? token(w, "MIXED") : r->seed_mode ? av_csv_uint(w, r->seed) : av_csv_empty(w)) &&
           token(w, r->seed_mode) && number(w, &run->steps_req) &&
           number(w, &r->step_budget) && number(w, &r->steps) &&
           aspect(w, run->aspect_req) && aspect(w, c->aspect.value) &&
           av_report_origin_emit(w, &c->aspect.origin) && aspect(w, r->aspect_render) &&
           option(w, run->sound_req, true) && option(w, r->sound, false) &&
           autopilot(w, run->auto_req, true) && autopilot(w, r->autopilot, false) &&
           option(w, run->diag_req, true) && option(w, r->diag, false) &&
           option(w, run->highscore_req, true) && option(w, r->highscore, false) &&
           token(w, r->renderer) && token(w, r->ack);
}

static bool extreme(av_csv_writer *w, const av_bcsv_number *n, uint8_t decimals)
{
    if (!n->present || !decimals) return number(w, n);
    return av_csv_ratio(w, (av_csv_u48){n->value, 0}, (av_csv_u48){10, 0},
                        1, 1, false, AV_CSV_FLOOR);
}

static bool timing(av_csv_writer *w, const av_bcsv_row *r)
{
    bool rate = r->ticks.present && r->frames.present;
    bool windows = r->window_rule != NULL;
    if (r->frames.present != (r->frame_basis != NULL) ||
        (r->frame_basis && !equal(r->frame_basis, "submitted") && !equal(r->frame_basis, "confirmed")) ||
        (unsigned)r->fps_round > AV_CSV_NEAREST || r->fps_decimals > 1 ||
        r->fps_min.present != r->fps_max.present ||
        (r->fps_min.present && (!rate || r->fps_min.value > r->fps_max.value)) ||
        (windows && (!r->window_ticks || (!equal(r->window_rule, "elapsed_ge") &&
                                          !equal(r->window_rule, "fixed_right")))) ||
        (!windows && (r->window_ticks || r->window_count))) return false;
    const char *rule = r->fps_round == AV_CSV_FLOOR ? "floor10" : "nearest10";
    return count(w, &r->frames) && token(w, r->frame_basis) && count(w, &r->ticks) &&
           (r->ticks.present ? av_csv_uint(w, 120) : av_csv_empty(w)) &&
           (rate ? av_csv_ratio(w, r->frames.value, r->ticks.value, 120, 1, false, r->fps_round)
                 : av_csv_empty(w)) &&
           extreme(w, &r->fps_min, r->fps_decimals) && extreme(w, &r->fps_max, r->fps_decimals) &&
           token(w, rate ? rule : NULL) && token(w, r->window_rule) &&
           (windows ? av_csv_uint(w, r->window_ticks) : av_csv_empty(w)) &&
           (windows ? av_csv_uint(w, r->window_count) : av_csv_empty(w));
}

static bool traffic(av_csv_writer *w, const av_bcsv_traffic *t, const av_bcsv_count *frames)
{
    return count(w, &t->sum) &&
           (t->sum.present && frames->present
            ? av_csv_ratio(w, t->sum.value, frames->value, 1, 0, false, AV_CSV_NEAREST)
            : av_csv_empty(w)) && number(w, &t->max);
}

static bool emit(av_csv_writer *w, const void *ctx, uint8_t index)
{
    const av_bcsv_job *job = ctx;
    const av_bcsv_run *run = job->run;
    av_bcsv_row row = {0};
    if (!job->sample(job->ctx, index, &row) ||
        row.end_hash.present != (row.end_hash_kind != NULL) ||
        (run->status == AV_BCSV_OK && row.status != AV_BCSV_OK)) return false;
    return av_csv_uint(w, 2) && av_csv_uint(w, index) && av_csv_uint(w, job->row_count) &&
           token(w, job->game) && av_report_meta_emit(w, job->meta) &&
           token(w, run->profile) && token(w, run->reference) &&
           state(w, run->status, run->reason) && state(w, row.status, row.reason) &&
           settings(w, run, job->meta->config, &row) && timing(w, &row) &&
           traffic(w, &row.total, &row.frames) && traffic(w, &row.geometry, &row.frames) &&
           traffic(w, &row.audio, &row.frames) &&
           number(w, &row.init_ticks) && number(w, &row.renderer_init_ticks) &&
           number(w, &row.renderer_upload_bytes) && number(w, &row.sound_init_ticks) &&
           number(w, &row.sound_upload_bytes) && token(w, row.end_hash_kind) &&
           number(w, &row.end_hash) && w->fields == AV_BCSV_CORE_FIELDS &&
           job->extra(w, job->ctx, index);
}

av_csv_status av_benchmark_csv_save(const av_bcsv_job *j, char *path, size_t path_cap,
                                    char *work, size_t capacity, av_csv_result *out)
{
    if (!out) return AV_CSV_ARG;
    *out = (av_csv_result){0};
    if (!j || !j->meta || !j->meta->config || !j->meta->build ||
        !equal(j->meta->build->build_profile, "development") ||
        !j->run || !j->run->profile || !*j->run->profile || !j->game || !*j->game ||
        !j->sample || !j->extra || !j->extra_fields) return AV_CSV_ARG;
    const char *ref = j->run->reference;
    if (!equal(ref, "REFERENCE") && !equal(ref, "MODIFIED") && !equal(ref, "CUSTOM"))
        return AV_CSV_ARG;
    if (j->extra_fields > UINT8_MAX - AV_BCSV_CORE_FIELDS) return AV_CSV_RANGE;
    av_csv_job file = {
        j->directory, j->stem, j->header, AV_BCSV_CORE_FIELDS + j->extra_fields,
        j->row_count, emit, j
    };
    return av_csv_save_new(&file, path, path_cap, work, capacity, out);
}
