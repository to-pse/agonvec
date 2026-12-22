/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Initials entry from AGONZONE score_screen.inc and AGONOIDS main.c. */
#include <agonvec/scoreedit.h>
#include <string.h>

bool av_scoreedit_init(av_scoreedit *edit, av_tick now, unsigned ticks_per_second,
                       uint8_t held, uint8_t key)
{
    if (!edit || !ticks_per_second || ticks_per_second > UINT8_MAX) return false;
    *edit = (av_scoreedit){.initials = {'A', 'A', 'A'}};
    edit->last = now;
    edit->rate = ticks_per_second;
    edit->timeout = 15 * ticks_per_second;
    edit->blocked = held;
    edit->key = key;
    return true;
}

bool av_scoreedit_update(av_scoreedit *edit, av_tick now, uint8_t held, uint8_t key)
{
    if (edit->status != AV_SCOREEDIT_ACTIVE) return false;
    if (av_expired(now, edit->last, edit->timeout)) {
        edit->status = AV_SCOREEDIT_TIMEOUT;
        return true;
    }

    held &= AV_INPUT_DIRECTIONS | AV_INPUT_FIRE;
    av_input_edges edges = {.held = edit->held};
    av_input_update(&edges, av_input_gate(&edit->blocked, held));
    edit->held = edges.held;
    /* Both games repeat after 18 two-tick updates, then every five. */
    uint8_t action = edges.pressed | av_input_repeat_poll(&edit->repeat,
        edges.held & AV_INPUT_DIRECTIONS, now, 36, 10);
    uint8_t typed = key == edit->key ? 0 : key;
    edit->key = key;
    /* VDP cursor down sends 0x0a, not an Enter key. */
    if (typed == '\r') {
        edit->status = AV_SCOREEDIT_CONFIRMED;
        return true;
    }
    /* Space in the shared keyboard mask already produces a fire edge. */
    if (typed == ' ' && (held & AV_INPUT_FIRE1)) typed = 0;
    if (typed >= 'a' && typed <= 'z') typed -= 'a' - 'A';
    if (typed && av_scores_initial(typed)) {
        edit->initials[edit->position] = typed;
        if (edit->position < 2) ++edit->position;
    } else {
        if (!action) return false;
        uint8_t pos = edit->position;
        if (action & AV_INPUT_LEFT) pos = pos ? pos - 1 : 2;
        if (action & AV_INPUT_RIGHT) pos = pos == 2 ? 0 : pos + 1;
        if (action & (AV_INPUT_UP | AV_INPUT_DOWN)) {
            static const char alphabet[] = AV_SCORES_ALPHABET;
            const char *p = strchr(alphabet, edit->initials[pos]);
            if (action & AV_INPUT_UP) p = p[1] ? p + 1 : alphabet;
            else p = p == alphabet ? alphabet + sizeof alphabet - 2 : p - 1;
            edit->initials[pos] = *p;
        }
        if (action & AV_INPUT_FIRE) {
            if (pos == 2) edit->status = AV_SCOREEDIT_CONFIRMED;
            else ++pos;
        }
        edit->position = pos;
    }
    av_restart(&edit->last, now);
    return edit->status == AV_SCOREEDIT_CONFIRMED;
}
