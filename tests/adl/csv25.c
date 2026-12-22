/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agon/mos.h>

#ifdef AGONVEC_CSV
#include <agonvec/csv.h>

static bool session(av_csv_writer *w, const void *ctx, uint8_t index)
{
    (void)ctx;
    (void)index;
    return av_csv_uint(w, 1) && av_csv_token(w, "DEMO", 4) &&
           av_csv_token(w, "0.1.0", 5) && av_csv_token(w, "4:3", 3) &&
           av_csv_uint(w, 7200) && av_csv_uint(w, 3600) &&
           av_csv_uint(w, UINT32_MAX) && av_csv_empty(w);
}

static const av_csv_job job = {
    "/", "demo-session-v1", "schema,game,version,aspect,ticks,frames,score,platform\n",
    8, 1, session, NULL
};
#endif

int main(void)
{
    mos_puts("DEMO 4:3 7200 ticks 3600 frames score 4294967295\r\n", 0, 0);
#ifdef AGONVEC_CSV
    char path[32], work[256];
    av_csv_result result;
    if (av_csv_save_new(&job, path, sizeof path, work, sizeof work, &result)) {
        mos_puts("CSV ERROR\r\n", 0, 0);
        return 1;
    }
    mos_puts(path, 0, 0);
    mos_puts("\r\n", 0, 0);
#endif
    return 0;
}
