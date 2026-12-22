/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_INPUT_AUTO_H
#define AGONVEC_INPUT_AUTO_H

#include <agonvec/input.h>

typedef struct {
    uint8_t port, buttons;  /* Observed port and fire mask after completion. */
} av_input_detection;

/* True requests an interactive phase. In a benchmark resolve auto to both. */
bool av_input_detect_begin(av_input_detection *state, av_input_options *options,
                           bool benchmark);

/* Supply the entry sample first. True completes the phase after release. */
bool av_input_detect_poll(av_input_detection *state, av_input_options *options,
                          const av_input_sample *sample);

#endif
