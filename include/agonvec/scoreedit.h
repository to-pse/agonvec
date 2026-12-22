/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef AGONVEC_SCOREEDIT_H
#define AGONVEC_SCOREEDIT_H

#include <agonvec/input.h>
#include <agonvec/scores.h>

enum { AV_SCOREEDIT_ACTIVE, AV_SCOREEDIT_CONFIRMED, AV_SCOREEDIT_TIMEOUT };

/* Caller-owned. Read initials (no terminator), position (0..2) and status. */
typedef struct {
    char initials[3];
    uint8_t position, status;
    av_tick last, timeout;
    av_input_repeat repeat;
    uint8_t rate, blocked, held, key;
} av_scoreedit;

/* Supply the entry levels, including any held ASCII key (zero if up).
 * A null editor or nominal rate outside 1..255 leaves the state intact. */
bool av_scoreedit_init(av_scoreedit *edit, av_tick now, unsigned ticks_per_second,
                       uint8_t held, uint8_t key);

/* One sample, not one simulation step. True only on the transition to
 * CONFIRMED or TIMEOUT. Further polls leave the accepted initials intact. */
bool av_scoreedit_update(av_scoreedit *edit, av_tick now, uint8_t held, uint8_t key);

static inline av_tick av_scoreedit_remaining(const av_scoreedit *edit, av_tick now)
{
    return edit->status == AV_SCOREEDIT_ACTIVE ? av_remaining(now, edit->last, edit->timeout) : 0;
}

#endif
