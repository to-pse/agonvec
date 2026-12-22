/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_TEST_INPUT_CASES_H
#define AGONVEC_TEST_INPUT_CASES_H

#include <agonvec/input.h>
#include <stddef.h>
#ifdef TEST_INPUT_AUTO
#include <agonvec/input_auto.h>
#endif
#ifdef AGONVEC_INPUT_CLI
#include <agonvec/cli.h>
#ifdef AGONVEC_BENCHMARK
#include <agonvec/benchmark.h>
#endif
#endif

/* Encode the expected masks into the published SDK bit positions. */
static uint16_t port_pins(unsigned mask)
{
    return ((mask & 1) ? 0x0001 : 0) | ((mask & 2) ? 0x0004 : 0) |
           ((mask & 4) ? 0x0010 : 0) | ((mask & 8) ? 0x0040 : 0) |
           ((mask & 16) ? 0x1000 : 0) | ((mask & 32) ? 0x4000 : 0);
}

static const char *input_sources(void)
{
    uint8_t map[16] = {0};
    av_input_sample s;
    /* Avoid folding the reference subtraction to the SDK's missing __snot. */
    volatile unsigned idle = 0xffffu;
    for (unsigned a = 0; a < 64; ++a) {
        unsigned pins = (unsigned)port_pins(a) * 2;
        for (unsigned b = 0; b < 64; ++b) {
            unsigned raw = idle - (pins + port_pins(b));
            av_input_read(&s, map, raw);
            if (s.joy1 != a || s.joy2 != b || s.keys) return "ports";
        }
    }
    for (unsigned k = 0; k < 32; ++k) {
        /* Surround every used key with unrelated held keys. */
        map[7] = k & 1 ? 255 : 253;
        map[5] = k & 2 ? 255 : 253;
        map[3] = k & 4 ? 255 : 253;
        map[15] = k & 8 ? 255 : 253;
        map[12] = k & 16 ? 255 : 251;
        av_input_read(&s, map, 0x50ef); /* P1 both fires, P2 left; unused pins low */
        if (s.keys != k || s.joy1 != 48 || s.joy2 != 4) return "keyboard";
    }
    av_input_options defaults = {0};
    s.keys = AV_INPUT_UP | AV_INPUT_FIRE1;
    s.joy1 = AV_INPUT_DOWN | AV_INPUT_LEFT;
    s.joy2 = AV_INPUT_RIGHT | AV_INPUT_FIRE2;
    if (defaults.joystick != AV_JOY_BOTH || defaults.controls != AV_CONTROLS_BOTH ||
        av_input_merge(&s, defaults.joystick) != 48 || av_input_union(&s, AV_JOY_BOTH) != 63 ||
        av_input_merge(&s, AV_JOY_1) != 20 || av_input_merge(&s, AV_JOY_2) != 57 ||
        av_input_merge(&s, AV_JOY_NONE) != 17 || av_input_merge(&s, AV_JOY_AUTO) != 17)
        return "merge";
    if (s.keys != 17 || s.joy1 != 6 || s.joy2 != 40) return "source mutation";
    return NULL;
}

static const char *input_transitions(void)
{
    /* Exercise the actual inline paths even under ADL constant folding. */
    volatile uint8_t up = AV_INPUT_UP, fire = AV_INPUT_FIRE1;
    av_input_edges a = {0}, b = {.held = fire};
    av_input_update(&a, up | fire);
    av_input_update(&b, fire);
    av_input_update(&a, up); /* Short tap with no simulation update. */
    av_input_update(&a, up);
    if (a.held != 1 || a.pressed != 17 || a.released != 16 || b.pressed || b.released)
        return "pending edges";
    av_input_consume(&a);
    if (a.held != 1 || a.pressed || a.released) return "catch-up";
    av_input_update(&a, up);
    av_input_update(&b, 32);
    if (a.pressed || a.released || b.held != 32 || b.pressed != 32 || b.released != 16)
        return "independent edges";
    uint8_t blocked = up | fire;
    if (av_input_gate(&blocked, 49) != 32 || av_input_gate(&blocked, 16) ||
        av_input_gate(&blocked, 17) != 1 || av_input_gate(&blocked, 0) ||
        av_input_gate(&blocked, 17) != 17) return "release gate";

    av_input_repeat r = {0}, other = {0};
    volatile av_tick origin = AV_TICK_MAX - 15, cadence = 10;
    if (av_input_repeat_poll(&r, up, origin, 36, 10) ||
        av_input_repeat_poll(&r, 1, 19, 36, 10) ||
        av_input_repeat_poll(&other, 2, 20, 2, 5) ||
        av_input_repeat_poll(&r, 1, 20, 36, 10) != 1 ||
        av_input_repeat_poll(&other, 2, 22, 2, 5) != 2 ||
        av_input_repeat_poll(&r, 1, 29, 36, 10) ||
        av_input_repeat_poll(&r, 1, 32, 36, cadence) != 1 ||
        av_input_repeat_poll(&r, 1, 40, 36, 10) != 1 ||
        av_input_repeat_poll(&r, 1, 500, 36, 10) != 1 ||
        av_input_repeat_poll(&r, 1, 500, 36, 10)) return "repeat cadence";
    if (av_input_repeat_poll(&r, up | AV_INPUT_RIGHT, 501, 36, 10) ||
        av_input_repeat_poll(&r, 9, 536, 36, 10) ||
        av_input_repeat_poll(&r, 9, 537, 36, 10) != 9 ||
        av_input_repeat_poll(&r, 0, 547, 36, 10) ||
        av_input_repeat_poll(&r, 9, 548, 36, 10) ||
        av_input_repeat_poll(&r, 9, 583, 36, 10) ||
        av_input_repeat_poll(&r, 9, 584, 36, 0)) return "repeat restart";
    return NULL;
}

#ifdef TEST_INPUT_AUTO
static bool detect(av_input_detection *d, av_input_options *o, uint8_t a, uint8_t b)
{
    av_input_sample s = {AV_INPUT_FIRE, a, b};
    return av_input_detect_poll(d, o, &s);
}

static const char *input_detection(void)
{
    av_input_detection d;
    av_input_options o = {0};
    if (av_input_detect_begin(&d, &o, false)) return "default prompt";
    o.joystick = AV_JOY_AUTO;
    o.controls = AV_CONTROLS_AUTO;
    if (!av_input_detect_begin(&d, &o, false) ||
        detect(&d, &o, 16, 0) || detect(&d, &o, 0, 0) || d.buttons ||
        detect(&d, &o, 16, 32) || detect(&d, &o, 0, 32) || detect(&d, &o, 0, 0) ||
        detect(&d, &o, 16, 0) || detect(&d, &o, 0, 32) || detect(&d, &o, 0, 0) ||
        d.buttons || o.joystick != AV_JOY_AUTO || o.controls != AV_CONTROLS_AUTO)
        return "ambiguous";
    if (detect(&d, &o, 1, 16) || detect(&d, &o, 1, 48) || detect(&d, &o, 1, 32) ||
        !detect(&d, &o, 1, 0) || o.joystick != AV_JOY_2 ||
        o.controls != AV_CONTROLS_2BUTTON || d.buttons != 48) return "joint selection";
    o.controls = AV_CONTROLS_AUTO;
    if (!av_input_detect_begin(&d, &o, false) || detect(&d, &o, 48, 0) ||
        detect(&d, &o, 48, 32) || !detect(&d, &o, 48, 0) ||
        o.joystick != AV_JOY_2 || d.buttons != 32 || o.controls != AV_CONTROLS_1BUTTON)
        return "controls only";
    o.joystick = AV_JOY_AUTO;
    if (!av_input_detect_begin(&d, &o, false) || detect(&d, &o, 0, 0) ||
        detect(&d, &o, 48, 0) || !detect(&d, &o, 0, 0) ||
        o.joystick != AV_JOY_1 || o.controls != AV_CONTROLS_1BUTTON) return "port only";
    o.joystick = AV_JOY_BOTH;
    o.controls = AV_CONTROLS_AUTO;
    if (!av_input_detect_begin(&d, &o, false) || detect(&d, &o, 0, 0) ||
        detect(&d, &o, 16, 0) || !detect(&d, &o, 0, 0) || d.port != AV_JOY_1 ||
        o.joystick != AV_JOY_BOTH || o.controls != AV_CONTROLS_1BUTTON) return "keep both";
    o.joystick = AV_JOY_NONE;
    o.controls = AV_CONTROLS_AUTO;
    if (av_input_detect_begin(&d, &o, false) || o.joystick != AV_JOY_NONE ||
        o.controls != AV_CONTROLS_BOTH) return "no joystick";
    o.joystick = AV_JOY_AUTO;
    o.controls = AV_CONTROLS_AUTO;
    if (av_input_detect_begin(&d, &o, true) || o.joystick != AV_JOY_BOTH ||
        o.controls != AV_CONTROLS_BOTH) return "benchmark";
    return NULL;
}
#endif

#ifdef AGONVEC_INPUT_CLI
static const av_cli_option *const input_options[] = {
    &av_cli_joystick, &av_cli_controls, &av_cli_seed,
#ifdef AGONVEC_BENCHMARK
    &av_cli_benchmark,
#endif
    NULL
};

static const char *input_cli(void)
{
    av_cli_args args;
    char *argv[] = {"test", "--joystick=auto", "--controls=auto", "--seed=7"};
    if (av_cli_parse(&args, 4, argv, input_options, NULL) != AV_CLI_OK ||
        args.input.joystick != AV_JOY_AUTO || args.input.controls != AV_CONTROLS_AUTO ||
        args.seed != 7) return "CLI auto";
    if (av_cli_parse(&args, 1, argv, input_options, NULL) != AV_CLI_OK ||
        args.input.joystick || args.input.controls) return "CLI defaults";
    argv[1] = "--joystick=1";
    argv[2] = "--controls=2button";
    argv[3] = "--joystick=none";
    if (av_cli_parse(&args, 4, argv, input_options, NULL) != AV_CLI_OK ||
        args.input.joystick != AV_JOY_NONE || args.input.controls != AV_CONTROLS_2BUTTON)
        return "CLI last";
    argv[2] = "--controls=1";
    if (av_cli_parse(&args, 3, argv, input_options, NULL) != AV_CLI_INVALID ||
        args.error_index != 2) return "CLI invalid";
    argv[1] = "--joystick=";
    if (av_cli_parse(&args, 2, argv, input_options, NULL) != AV_CLI_MISSING)
        return "CLI missing";
#ifdef AGONVEC_BENCHMARK
    av_benchmark_cli request = {0};
    argv[1] = "--benchmark";
    argv[2] = "--joystick=2";
    if (av_cli_parse(&args, 3, argv, input_options, &request) != AV_CLI_OK ||
        !request.requested || args.input.joystick != AV_JOY_2) return "CLI benchmark";
#endif
    return NULL;
}
#endif

static const char *input_cases(void)
{
    const char *failure = input_sources();
    if (!failure) failure = input_transitions();
#ifdef TEST_INPUT_AUTO
    if (!failure) failure = input_detection();
#endif
#ifdef AGONVEC_INPUT_CLI
    if (!failure) failure = input_cli();
#endif
    return failure;
}

#endif
