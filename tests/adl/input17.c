/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/mos_input.h>
#include <agon/vdp.h>
#include "../input_cases.h"

_Static_assert(sizeof(av_input_sample) == 3 && offsetof(av_input_sample, joy1) == 1 &&
               offsetof(av_input_sample, joy2) == 2, "ADL sampler layout");
_Static_assert(sizeof(av_input_options) == 2 && sizeof(av_input_edges) == 3 &&
               sizeof(av_input_repeat) == 5, "ADL input state sizes");
#ifdef TEST_INPUT_AUTO
_Static_assert(sizeof(av_input_detection) == 2, "ADL detection size");
#endif

static void hex(uint8_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[] = {digits[value >> 4], digits[value & 15], 0};
    mos_putstring(text);
}

/* Fab CLI with no live player: compare two stable GPIO reads and the
 * cached bitmap against the original per-row SDK path. */
static const char *live(void)
{
    const volatile uint8_t *map = av_mos_input_init();
    if (!map || map != mos_getkbmap()) return "map";
    av_input_sample s;
    uint16_t j = getJoystickButtons();
    av_mos_input_read(&s, map);
    mos_putstring("input17: GPIO=");
    hex(j >> 8);
    hex(j);
    mos_putstring(" keys=");
    hex(s.keys);
    mos_putstring("\r\n");
    uint8_t keys = (vdp_getKeyMap(7) & 2 ? 1 : 0) | (vdp_getKeyMap(5) & 2 ? 2 : 0) |
                   (vdp_getKeyMap(3) & 2 ? 4 : 0) | (vdp_getKeyMap(15) & 2 ? 8 : 0) |
                   (vdp_getKeyMap(12) & 4 ? 16 : 0);
    if (keys != s.keys) return "live keys";
    if (!!(s.joy1 & 1) != joystick1_UP(j) || !!(s.joy1 & 2) != joystick1_DOWN(j) ||
        !!(s.joy1 & 4) != joystick1_LEFT(j) || !!(s.joy1 & 8) != joystick1_RIGHT(j) ||
        !!(s.joy1 & 16) != joystick1_BUTTON1(j) || !!(s.joy1 & 32) != joystick1_BUTTON2(j) ||
        !!(s.joy2 & 1) != joystick2_UP(j) || !!(s.joy2 & 2) != joystick2_DOWN(j) ||
        !!(s.joy2 & 4) != joystick2_LEFT(j) || !!(s.joy2 & 8) != joystick2_RIGHT(j) ||
        !!(s.joy2 & 16) != joystick2_BUTTON1(j) || !!(s.joy2 & 32) != joystick2_BUTTON2(j))
        return "live GPIO";
    return NULL;
}

int main(int argc, char **argv)
{
    const char *failure = live();
    if (!failure) failure = input_cases();
#ifdef AGONVEC_INPUT_CLI
    av_cli_args args;
    if (!failure && (av_cli_parse(&args, argc, argv, input_options, NULL) != AV_CLI_OK ||
        args.input.joystick != AV_JOY_2 || args.input.controls != AV_CONTROLS_1BUTTON))
        failure = "MOS argv";
#else
    (void)argc;
    (void)argv;
#endif
    mos_putstring("input17: ");
    mos_putstring(failure ? failure : "OK");
    mos_putstring("\r\n");
    return failure != NULL;
}
