/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/resident.h>
#include <agon/mos.h>
#include <agon/vdp.h>
#include <string.h>

enum { SHAPE = 0x5641 };

#define PIXEL_LINE "Pixel (0,0) index/RGB: expected 03/FFFFFF, received --/------"
static char labels[] =
    "\020\021\003"                 /* CLG, text colour 3 */
    "\037\033\003" "AGONVEC  /  RESIDENT TEST"
    "\037\021\010" "DIRECT"
    "\037\070\010" "RESIDENT"
    "\037\022\070" "PIXEL: OK     GP: OK     ESC: RETURN TO MOS"
    "\022\000\001"                 /* graphics colour 1 */
    "\037\012\065" PIXEL_LINE;

static void hex_byte(char *p, uint8_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    p[0] = digits[value >> 4];
    p[1] = digits[value & 15];
}

static bool check_pixel(void)
{
    /* The point packet is R,G,B,index. MOS stores the first three bytes
     * as a little-endian word and the logical index separately. */
    uint24_t rgb = sys_vars->scrpixel;
    uint8_t index = sys_vars->scrpixelIndex;
    char *got = labels + sizeof labels - sizeof "--/------";
    hex_byte(got, index);
    hex_byte(got + 3, rgb);
    hex_byte(got + 5, rgb >> 8);
    hex_byte(got + 7, rgb >> 16);
    return index == 3 && rgb == 0xffffff;
}

/* Relative to an absolute origin. The last point is (-24,0), deliberately
 * different from both the origin and the nose. */
static bool shape(av_plot_writer *w)
{
    return av_plot_relative(w, AV_PLOT_MOVE, 54, 0) &&
           av_plot_relative(w, AV_PLOT_DRAW, -96, -32) &&
           av_plot_relative(w, AV_PLOT_DRAW, 18, 32) &&
           av_plot_relative(w, AV_PLOT_DRAW, -18, 32) &&
           av_plot_relative(w, AV_PLOT_DRAW, 96, -32) &&
           av_plot_relative(w, AV_PLOT_DRAW, -78, 0);
}

/* Direct continuation from the actual VDP pen, with no repositioning. */
static bool trail(av_plot_writer *w)
{
    return av_plot_relative(w, AV_PLOT_DRAW, -34, -9) &&
           av_plot_relative(w, AV_PLOT_DRAW, -16, 9);
}

static bool frame(av_resident *bank, int shift)
{
    uint8_t list[256];
    av_plot_writer w;
    av_plot_init(&w, list, sizeof list - sizeof av_vdp_swap);
    for (int y = 140; y <= 380; y += 120) {
        if (!av_plot_absolute(&w, AV_PLOT_MOVE, 160 + shift, y) ||
            !shape(&w) || !trail(&w) ||
            !av_resident_at(&w, bank, SHAPE, 480 + shift, y) ||
            !trail(&w)) return false;
        shift = -shift;
    }
    memcpy(w.next, av_vdp_swap, sizeof av_vdp_swap);
    return av_vdp_send(bank->vdp, (const uint8_t *)labels, sizeof labels - 1) &&
           av_vdp_send(bank->vdp, list, av_plot_size(&w) + sizeof av_vdp_swap) &&
           av_vdp_request(bank->vdp);
}

static const char *run(av_vdp *v, av_resident *bank)
{
    static const uint8_t palette[] = {
        19, 0, 255, 0, 0, 0, 19, 1, 255, 0, 255, 255, 19, 3, 255, 255, 255, 255
    };
    static const uint8_t pixel[] = {16, 18, 0, 3, 25, 0x45, 0, 0, 0, 0};
    /* Fab reads the visible page in mode 129. Flush alone does not swap.
     * Put the same marker on both pages before asking for its colour. */
    if (!av_vdp_enter(v) || !av_vdp_send(v, palette, sizeof palette) ||
        !av_vdp_send(v, pixel, sizeof pixel) ||
        !av_vdp_send(v, av_vdp_swap, sizeof av_vdp_swap) ||
        !av_vdp_request(v) || !av_vdp_drain(v)) return "GP failed";
    if (!av_vdp_send(v, pixel, sizeof pixel) || !av_vdp_pixel(v, true))
        return "GP OK; pixel timeout";
    if (!check_pixel()) return "GP OK; wrong pixel colour";

    uint8_t program[36];
    av_plot_writer w;
    av_plot_init(&w, program, sizeof program);
    if (!shape(&w) || !av_resident_init(bank, v, SHAPE, 1) ||
        !av_resident_upload(bank, program, av_plot_size(&w)))
        return "Pixel/GP OK; resident setup failed or ID busy";

    int shift = 0, step = 1;
    while (vdp_getKeyCode() != 27) {
        if (!frame(bank, shift)) return "Frame or GP failed";
        shift += step;
        if (shift == 48 || shift == -48) step = -step;
    }
    return NULL;
}

int main(void)
{
    av_vdp v;
    av_resident bank = {0};
    av_vdp_init(&v);
    const char *failure = run(&v, &bank);
    if (!av_resident_release(&bank) && !failure) failure = "Release failed";
    if (!av_vdp_leave(&v) && !failure) failure = "VDP error";
    mos_putstring(failure ? failure : "Pixel/GP OK; released");
    mos_putstring("\r\n");
    if (labels[sizeof labels - sizeof "--/------"] != '-') {
        mos_putstring(labels + sizeof labels - sizeof PIXEL_LINE);
        mos_putstring("\r\n");
    }
    /* Report interactive failures above. MOS interprets 1 as an SD error. */
    return 0;
}
