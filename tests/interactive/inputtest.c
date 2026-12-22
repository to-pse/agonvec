/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/cli.h>
#include <agonvec/input_auto.h>
#include <agonvec/mos_input.h>
#include <agon/vdp.h>

static const av_cli_option *const options[] = {
    &av_cli_joystick, &av_cli_controls, NULL
};

static void text(uint8_t x, uint8_t y, const char *s)
{
    vdp_cursor_tab(x, y);
    mos_putstring(s);
}

static void hex(uint8_t x, uint8_t y, uint8_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    char field[] = {digits[value >> 4], digits[value & 15], 0};
    text(x, y, field);
}

static void screen(void)
{
    vdp_cursor_enable(false);
    vdp_cls();
    text(1, 0, "AGONVEC  /  INPUT TEST");
    text(1, 2, "JOYSTICK 1 :");
    text(21, 2, "JOYSTICK 2 :");
    text(1, 9, "Last + --  - --");
    text(21, 9, "Last + --  - --");
    text(1, 11, "GPIO:");
    text(13, 11, "Keys:");
    text(23, 11, "Merged:");
    text(1, 12, "Last merged + --  - --");
    text(1, 14, "Joystick:");
    text(20, 14, "Controls:");
    text(1, 17, "Arrows + Space        [ ] held");
    text(1, 18, "+ pressed             - released");
    text(1, 19, "R detect again        ESC exit");
}

/* Leave the last nonzero press and release visible independently. */
static void changes(av_input_edges *edges, uint8_t mask, uint8_t x, uint8_t y, bool reset)
{
    if (reset) {
        edges->held = mask;
        text(x, y, "--  - --");
        return;
    }
    av_input_update(edges, mask);
    if (edges->pressed) hex(x, y, edges->pressed);
    if (edges->released) hex(x + 6, y, edges->released);
    av_input_consume(edges);
}

static void port(uint8_t x, av_input_edges *edges, uint8_t mask, bool first)
{
    static const struct {
        uint8_t bit, x, y;
        const char *up, *down;
    } labels[] = {
        {AV_INPUT_UP,    6, 4, " up ",     "[UP]"},
        {AV_INPUT_LEFT,  0, 5, " left ",   "[LEFT]"},
        {AV_INPUT_RIGHT, 10, 5, " right ", "[RIGHT]"},
        {AV_INPUT_DOWN,  5, 6, " down ",   "[DOWN]"},
        {AV_INPUT_FIRE1, 0, 8, " fire 1 ", "[FIRE 1]"},
        {AV_INPUT_FIRE2, 9, 8, " fire 2 ", "[FIRE 2]"}
    };
    uint8_t changed = first ? 63 : edges->held ^ mask;
    if (!changed) return;
    hex(x + 13, 2, mask);
    for (unsigned i = 0; i < sizeof labels / sizeof labels[0]; ++i) {
        if (changed & labels[i].bit)
            text(x + labels[i].x, labels[i].y,
                 mask & labels[i].bit ? labels[i].down : labels[i].up);
    }
    changes(edges, mask, x + 7, 9, first);
}

static void configuration(const av_input_options *active, const av_input_detection *d,
                          bool detecting)
{
    static const char *const ports[] = {"both", "1   ", "2   ", "none", "auto"};
    static const char *const layouts[] = {"both   ", "1button", "2button", "auto   "};
    text(11, 14, ports[active->joystick]);
    text(30, 14, layouts[active->controls]);
    text(1, 15, "                                     ");
    if (!detecting) {
        if (!d->buttons) {
            text(1, 15, "Ready");
            return;
        }
        text(1, 15, "Detected port");
        text(15, 15, ports[d->port]);
        text(19, 15, "Fire mask:");
        hex(30, 15, d->buttons);
    } else if (d->port == AV_JOY_NONE) {
        text(1, 15, "Auto: release all fire buttons");
    } else if (!d->buttons) {
        text(1, 15, "Auto: press fire buttons on one stick");
    } else {
        text(1, 15, "Auto: release to finish");
    }
}

int main(int argc, char **argv)
{
    av_cli_args args;
    if (av_cli_parse(&args, argc, argv, options, NULL) != AV_CLI_OK) {
        mos_putstring("inputtest: invalid option\r\n"
                      "--joystick=both|1|2|none|auto\r\n"
                      "--controls=both|1button|2button|auto\r\n");
        return 1;
    }
    const volatile uint8_t *map = av_mos_input_init();
    av_input_options active = args.input;
    av_input_detection detection;
    bool detecting = av_input_detect_begin(&detection, &active, false);
    av_input_edges left = {0}, right = {0}, merged = {0};
    uint16_t last_raw = 0;
    uint8_t last_keys = 0;
    bool first = true, r_down = false;
    screen();
    for (;;) {
        uint8_t key = vdp_getKeyCode();
        if (key == 27 || (map[14] & 1)) break;
        bool r = key == 'r' || key == 'R' || (map[6] & 8);
        bool restart = r && !r_down;
        r_down = r;
        uint8_t previous = active.joystick;
        if (restart) {
            active = args.input;
            if (active.joystick == AV_JOY_NONE ||
                (active.joystick != AV_JOY_AUTO && active.controls != AV_CONTROLS_AUTO)) {
                active.joystick = AV_JOY_AUTO;
                active.controls = AV_CONTROLS_AUTO;
            }
            detecting = av_input_detect_begin(&detection, &active, false);
        }

        /* Display and decode the very same active-low word. */
        uint16_t raw = getJoystickButtons();
        av_input_sample sample;
        av_input_read(&sample, map, raw);
        uint8_t old_port = detection.port;
        bool done = detecting && av_input_detect_poll(&detection, &active, &sample);
        if (done) detecting = false;
        if (first || restart || done || detection.port != old_port)
            configuration(&active, &detection, detecting);

        port(1, &left, sample.joy1, first);
        port(21, &right, sample.joy2, first);
        if (first || raw != last_raw) {
            hex(7, 11, raw >> 8);
            hex(9, 11, raw);
            last_raw = raw;
        }
        if (first || sample.keys != last_keys) {
            hex(19, 11, sample.keys);
            last_keys = sample.keys;
        }
        uint8_t mask = av_input_merge(&sample, active.joystick);
        bool reset = first || previous != active.joystick;
        if (reset || mask != merged.held) {
            hex(31, 11, mask);
            changes(&merged, mask, 15, 12, reset);
        }
        first = false;
    }
    vdp_cls();
    vdp_cursor_enable(true);
    return 0;
}
