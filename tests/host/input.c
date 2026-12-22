/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../input_cases.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static void combinations(void)
{
    av_input_sample s;
    for (s.joy1 = 0; s.joy1 < 64; ++s.joy1)
        for (s.joy2 = 0; s.joy2 < 64; ++s.joy2)
            for (s.keys = 0; s.keys < 32; ++s.keys) {
                uint8_t bits = s.keys | s.joy1 | s.joy2;
                CHECK(av_input_union(&s, AV_JOY_1) == (s.keys | s.joy1));
                CHECK(av_input_union(&s, AV_JOY_2) == (s.keys | s.joy2));
                CHECK(av_input_union(&s, AV_JOY_NONE) == s.keys);
                CHECK(av_input_union(&s, AV_JOY_BOTH) == bits);
                unsigned x = !!(bits & 8) - !!(bits & 4) + 1;
                unsigned y = !!(bits & 2) - !!(bits & 1) + 1;
                const uint8_t horizontal[] = {4, 0, 8}, vertical[] = {1, 0, 2};
                CHECK(av_input_merge(&s, AV_JOY_BOTH) ==
                      (horizontal[x] | vertical[y] | (bits & AV_INPUT_FIRE)));
            }
}

#ifdef AGONVEC_INPUT_CLI
static void choices(void)
{
    char *ports[] = {"--joystick=both", "--joystick=1", "--joystick=2",
                     "--joystick=none", "--joystick=auto"};
    char *layouts[] = {"--controls=both", "--controls=1button",
                       "--controls=2button", "--controls=auto"};
    av_cli_args args;
    for (unsigned j = 0; j < 5; ++j)
        for (unsigned c = 0; c < 4; ++c) {
            char *argv[] = {"test", ports[j], layouts[c]};
            CHECK(av_cli_parse(&args, 3, argv, input_options, NULL) == AV_CLI_OK);
            CHECK(args.input.joystick == j && args.input.controls == c);
        }
    char *invalid[] = {"--joystick=0", "--joystick=3", "--joystick=Both",
                       "--controls=2buttons", "--controls=none"};
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        char *argv[] = {"test", invalid[i]};
        CHECK(av_cli_parse(&args, 2, argv, input_options, NULL) == AV_CLI_INVALID);
    }
}
#endif

int main(void)
{
    const char *failure = input_cases();
    if (failure) {
        fprintf(stderr, "input: %s\n", failure);
        return 1;
    }
    combinations();
#ifdef AGONVEC_INPUT_CLI
    choices();
#endif
    puts("input: OK");
    return 0;
}
