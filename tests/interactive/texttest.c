/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/mos_clock.h>
#include <agonvec/scoreedit_view.h>
#include <agonvec/scores_view.h>
#include <agonvec/text_resident.h>
#include <agon/vdp.h>

enum { SMALL = 0x5600, LARGE = SMALL + AV_TEXT_ALL };
static av_text_field small, large, direct12, direct32;
static uint8_t list[AV_SCORES_VIEW_BYTES];
static av_score_entry rows[] = {
    {UINT32_MAX, "ACE"}, {3000000000UL, "CPU"}, {123456789, "VDP"}, {7654321, "A&B"},
    {654321, "Z80"}, {99999, "MAX"}, {42100, "K.T"}, {1234, "1UP"}, {100, "WOW"}, {1, "END"}
};
static const av_scores scores = {rows, 10, 10};

static bool release(void)
{
    bool ok = av_resident_release(&large.bank);
    return av_resident_release(&small.bank) && ok;
}

static bool prepare(av_vdp *v, const av_display *display)
{
    return av_text_field_init(&direct12, display, 12) &&
           av_text_field_init(&direct32, display, 32) &&
           av_text_resident_init(&small, v, SMALL, display, 12, AV_TEXT_ALL) &&
           av_text_resident_init(&large, v, LARGE, display, 32, AV_TEXT_ALL);
}

static bool column(av_plot_writer *w, int x, const av_text_field *body,
                   const av_text_field *title)
{
    av_text_layout l = {x, 0, 0, AV_ANCHOR_CENTER, AV_ANCHOR_START, AV_TEXT_QUESTION};
#define LINE(field, y_pos, s) \
    (l.y = y_pos, av_text_field_write(w, field, &l, s, sizeof(s) - 1) == AV_TEXT_OK)
    return LINE(title, 30, "AGONVEC") && LINE(body, 110, "ABCDEFGHIJKLM") &&
           LINE(body, 145, "NOPQRSTUVWXYZ") && LINE(body, 180, "0123456789") &&
           LINE(body, 215, ". , : ; ! ? * & / - ^") && LINE(title, 265, "A.8,:;!?") &&
           LINE(body, 345, "SCORE");
#undef LINE
}

static bool number(av_plot_writer *w, int x, const av_text_field *field, uint32_t score)
{
    av_text_layout l = {x, 375, 0, AV_ANCHOR_CENTER, AV_ANCHOR_START, AV_TEXT_SKIP};
    return av_text_field_number(w, field, &l, score, 6) == AV_TEXT_OK;
}

static bool present(av_vdp *v, const av_plot_writer *w, int page, bool wide)
{
    static const char header[] = "\020\021\003\022\000\001\037\002\071"
        "1:Compare  2:Direct table  3:Resident table  4:Editor  A:Aspect  ESC:Exit";
    static const char modes[][6] = {"4:3  ", "16:9 "};
    static const char pages[][10] = {"COMPARE  ", "DIRECT   ", "RESIDENT ", "EDITOR   "};
    static const char labels[] = "\037\021\012DIRECT\037\070\012RESIDENT";
    static const uint8_t home[] = {31, 1, 0};
    return av_vdp_send(v, (const uint8_t *)header, sizeof header - 1) &&
           av_vdp_send(v, home, sizeof home) &&
           av_vdp_send(v, (const uint8_t *)modes[wide], 5) &&
           av_vdp_send(v, (const uint8_t *)pages[page], 9) &&
           (page || av_vdp_send(v, (const uint8_t *)labels, sizeof labels - 1)) &&
           av_vdp_send(v, w->data, av_plot_size(w)) &&
           av_vdp_send(v, av_vdp_swap, sizeof av_vdp_swap) && av_vdp_request(v);
}

static const char *run(av_vdp *v)
{
    /* As in residenttest, put white at (0,0) on both pages before POINT. */
    static const uint8_t setup[] = {
        19, 0, 255, 0, 0, 0, 19, 1, 255, 0, 255, 255, 19, 3, 255, 255, 255, 255,
        16, 18, 0, 3, 25, 0x45, 0, 0, 0, 0
    };
    if (!av_vdp_enter(v) || !av_vdp_send(v, setup, sizeof setup) ||
        !av_vdp_send(v, av_vdp_swap, sizeof av_vdp_swap) || !av_vdp_request(v) ||
        !av_vdp_drain(v) || !av_vdp_send(v, setup + 18, sizeof setup - 18) ||
        !av_vdp_pixel(v, true)) return "VDP setup or pixel reply failed";
    if (sys_vars->scrpixelIndex != 3 || sys_vars->scrpixel != 0xffffff)
        return "Pixel colour mismatch";

    av_display display = {false};
    if (!prepare(v, &display)) return "Font setup failed or IDs busy";
    int page = 0;
    uint8_t previous = 0;
    bool changed = true;
    av_tick last = 0;
    av_plot_writer prefix;
    uint32_t score = 99990;
    while (true) {
        uint8_t key = vdp_getKeyCode();
        if (key == 27) return NULL;
        if (key != previous) {
            previous = key;
            if (key >= '1' && key <= '4') {
                page = key - '1';
                changed = true;
            } else if (key == 'a' || key == 'A') {
                display.wide = !display.wide;
                if (!release() || !prepare(v, &display)) return "Font switch failed";
                changed = true;
            }
        }
        av_tick now = av_mos_now();
        if (!changed && (page || !av_expired(now, last, 12))) continue;
        last = now;
        if (changed) {
            av_plot_init(&prefix, list, sizeof list);
            if (!page) {
                if (!column(&prefix, 160, &direct12, &direct32) ||
                    !column(&prefix, 480, &small, &large)) return "Comparison too large";
            } else if (page == 3) {
                av_scoreedit edit;
                av_scoreedit_init(&edit, now, 120, 0, 0);
                av_scoreedit_update(&edit, now, 0, 'V');
                av_scoreedit_update(&edit, now, 0, 'D');
                av_scoreedit_update(&edit, now, 0, 'P');
                if (!av_scoreedit_draw(&prefix, &display, &edit, UINT32_MAX, now))
                    return "Editor too large";
            } else if (!av_scores_draw(&prefix, &scores, page == 1 ? &direct32 : &large,
                                       page == 1 ? &direct12 : &small)) return "Table too large";
            changed = false;
        }
        /* Reuse the unchanged comparison prefix; replace only the two values. */
        av_plot_writer w = prefix;
        if (!page) {
            if (!number(&w, 160, &direct32, score) || !number(&w, 480, &large, score))
                return "Score too large";
            ++score;
        }
        if (!present(v, &w, page, display.wide) || (page && !av_vdp_drain(v)))
            return "VDP output failed";
    }
}

int main(void)
{
    av_vdp v;
    av_vdp_init(&v);
    const char *failure = run(&v);
    if (!release() && !failure) failure = "Font release failed";
    if (!av_vdp_leave(&v) && !failure) failure = "VDP error";
    mos_putstring(failure ? failure : "Text test: fonts released");
    mos_putstring("\r\n");
    return 0; /* MOS treats 1 as an SD error. */
}
