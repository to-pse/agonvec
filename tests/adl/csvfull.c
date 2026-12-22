/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/csv.h>
#include <agon/mos.h>

/* Cross the 64 KiB boundary without keeping a second copy of the report. */
static char payload[801];

static bool sample(av_csv_writer *w, const void *ctx, uint8_t index)
{
    if (ctx && index == 2) return false;
    return av_csv_uint(w, index) && av_csv_uint(w, 85) &&
           av_csv_uint(w, 16777216UL) && av_csv_token(w, payload, 800);
}

int main(void)
{
    char path[32], work[832];
    av_csv_result r;
    av_csv_job job = {
        "/", "demo-bench-v2", "row_index,row_count,value,payload\n",
        4, 85, sample, payload
    };
    for (unsigned i = 0; i < 800; ++i) payload[i] = 'X';
    if (av_csv_save_new(&job, path, sizeof path, work, sizeof work, &r) != AV_CSV_EMIT ||
        r.failed_row != 2 || r.rows_written != 1 || !r.close_attempted || r.close_code)
        return 1;
    mos_puts(path, 0, 0);
    mos_puts(" partial\r\n", 0, 0);
    job.ctx = NULL;
    if (av_csv_save_new(&job, path, sizeof path, work, sizeof work, &r) ||
        r.rows_written != 85 || r.written_bytes <= 65535UL)
        return 1;
    mos_puts(path, 0, 0);
    mos_puts(" full\r\n", 0, 0);
    return 0;
}
