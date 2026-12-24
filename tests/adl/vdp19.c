/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/vdp.h>
#include <agonvec/mos_clock.h>
#include <string.h>

_Static_assert(sizeof(av_vdp) == 8, "ADL transport state");
_Static_assert(sizeof(av_vdp_fence) == 8, "ADL caller timestamps");

/* Capture split transitions only. The original live test goes to MOS. */
static const uint8_t mode_bytes[] = {22, 129, 23, 0, 0xc0, 0, 23, 1, 0, 22, 0, 23, 1, 1};
static const uint8_t offsets[] = {0, 2, 6, 9, 11, 14};
static unsigned block;
static bool recording, bad;

void _real__mos_puts(const char *data, size_t n, char delimiter);
void _wrap__mos_puts(const char *data, size_t n, char delimiter)
{
    if (!recording) {
        _real__mos_puts(data, n, delimiter);
        return;
    }
    if (block >= 5 || delimiter || n != (size_t)(offsets[block + 1] - offsets[block]) ||
        memcmp(data, mode_bytes + offsets[block], n)) bad = true;
    ++block;
}

static bool split_modes(void)
{
    volatile uint8_t echo = 11;
    av_vdp v = {&echo, 10, 10, AV_VDP_PENDING};
    av_vdp_fence f = {10, 0};
    uint32_t gate = 12;
    if (av_vdp_enter_split(&v, 129) || av_vdp_leave_split(&v, 0) || block ||
        av_vdp_drain_measured(&v, &f, &gate) != AV_VDP_READY || f.end != gate ||
        !av_vdp_enter_split(&v, 129) || block != 3 ||
        !av_vdp_leave_split(&v, 0) || block != 5) return false;
    for (uint8_t cause = AV_VDP_TIMEOUT; cause <= AV_VDP_MISMATCH; ++cause) {
        v.status = cause;
        block = 3;
        if (av_vdp_enter_split(&v, 129) || av_vdp_leave_split(&v, 0) ||
            block != 5 || v.status != cause) return false;
    }
    return !bad;
}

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

    av_vdp_fence f = {UINT32_MAX - 100, 0};
    uint32_t gate = 18;
    v.status = AV_VDP_PENDING;
    if (av_vdp_drain_measured(&v, &f, &gate) != AV_VDP_READY ||
        f.end - f.start != 119 || v.last != 12) return "wrapped gate";
    v.status = AV_VDP_PENDING;
    ++echo;
    ++gate;
    if (av_vdp_drain_measured(&v, &f, &gate) != AV_VDP_ERROR ||
        v.status != AV_VDP_TIMEOUT || f.end != gate) return "late gate";
    v.status = AV_VDP_PENDING;
    f.start = av_vdp_now() - 0x1000000u;
    if (av_vdp_drain_measured(&v, &f, NULL) != AV_VDP_ERROR ||
        v.status != AV_VDP_TIMEOUT || f.end - f.start < 0x1000000u) return "high byte";
    return NULL;
}

static bool measured(av_vdp *v, bool async)
{
    av_vdp_fence f = {av_vdp_now(), 0};
    if (!av_vdp_request_measured(v, &f) || av_vdp_request_measured(v, &f))
        return false;
    uint32_t gate = async ? av_vdp_now() : 0;
    uint8_t result = av_vdp_drain_measured(v, &f, async ? &gate : NULL);
    if (result != AV_VDP_READY && result != AV_VDP_BLOCKED) return false;
    if (async && result == AV_VDP_READY && f.end != gate) return false;
    return f.end - f.start < 120 && v->status == AV_VDP_OK &&
           av_vdp_drain_measured(v, &f, NULL) == AV_VDP_IDLE;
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
    if (!measured(v, false) || !measured(v, true)) return "measured GP";
    /* Fab CLI echoes GP but does not implement the point response. */
    if (av_vdp_pixel(v, true) || v->status != AV_VDP_TIMEOUT ||
        av_vdp_send(v, av_vdp_swap, 3)) return "expected Fake VDP timeout";
    return NULL;
}

int main(void)
{
    av_vdp v;
    av_vdp_init(&v);
    recording = true;
    const char *failure = split_modes() ? NULL : "split modes";
    recording = false;
    if (!failure) failure = faults();
    if (!failure && av_vdp_enter(&v)) {
        failure = live(&v);
        if (av_vdp_leave(&v) && !failure) failure = "lost error";
    } else if (!failure) failure = "mode";
    mos_putstring("\r\nvdp19: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
