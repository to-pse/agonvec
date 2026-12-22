/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/vdp.h>
#include <agonvec/mos_clock.h>

_Static_assert(sizeof(av_vdp) == 8, "ADL transport state");

/* Inject pending observations in local storage, never into MOS sysvars. */
static const char *faults(void)
{
    volatile uint8_t echo = 13;
    av_vdp v = {&echo, av_mos_now(), 11, AV_VDP_PENDING};
    if (av_vdp_send(&v, av_vdp_swap, 3) || v.status != AV_VDP_MISMATCH)
        return "mismatch";
    echo = 12;
    if (av_vdp_drain(&v) || av_vdp_request(&v)) return "late echo";
    v.status = AV_VDP_PENDING;
    v.start = av_mos_now() - 120;
    if (av_vdp_drain(&v) || v.status != AV_VDP_TIMEOUT) return "deadline";
    return NULL;
}

static const char *live(av_vdp *v)
{
    /* NUL is ignored by the VDP. Markers at the boundaries are checked
     * on stdout, including the final byte of a full MOS block. */
    static uint8_t data[65535];
    if (av_vdp_send(v, NULL, 1) || av_vdp_send(v, data, 0) ||
        av_vdp_send(v, data, 65536)) return "length";
    data[0] = 'V';
    data[65534] = 'D';
    if (!av_vdp_send(v, data, sizeof data)) return "long";
    data[0] = 'P';
    if (!av_vdp_send(v, data, 1) || !av_vdp_request(v) ||
        v->status != AV_VDP_PENDING || av_vdp_request(v)) return "submit";
    data[0] = '1';
    data[255] = '9';
    if (!av_vdp_send(v, data, 256) || v->status != AV_VDP_OK) return "early";
    data[0] = '\r';
    data[1] = '\n';
    if (!av_vdp_send(v, data, 2)) return "reuse";

    uint8_t before = *v->gp;
    for (unsigned i = 0; i < 256; ++i) {
        if (!av_vdp_request(v) || !av_vdp_drain(v) ||
            *v->gp != (uint8_t)(before + i + 1)) return "echo";
    }
    if (!av_vdp_drain(v) || !av_vdp_send(v, av_vdp_swap, sizeof av_vdp_swap) ||
        !av_vdp_request(v) || !av_vdp_drain(v)) return "swap";
    /* Fab CLI echoes GP but does not implement the point response. */
    if (av_vdp_pixel(v, true) || v->status != AV_VDP_TIMEOUT ||
        av_vdp_send(v, av_vdp_swap, 3)) return "expected Fake VDP timeout";
    return NULL;
}

int main(void)
{
    av_vdp v;
    av_vdp_init(&v);
    const char *failure = faults();
    if (!failure && av_vdp_enter(&v)) {
        failure = live(&v);
        if (av_vdp_leave(&v) && !failure) failure = "lost error";
    } else if (!failure) failure = "mode";
    mos_putstring("\r\nvdp19: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
