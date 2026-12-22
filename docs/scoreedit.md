# Highscore initials

Select [`scoreedit`](../include/agonvec/scoreedit.h) for the editor alone.
It adds `scores` and uses the inline [input](input.md) and [clock](clock.md)
helpers. Select `scoreedit_view` for the optional vector layout. Neither
module polls devices, runs a loop, changes the table or saves a file.

## One editor per entry

```c
#include <agonvec/scoreedit.h>

/* Call after the game has established that the score qualifies. */
bool begin_entry(av_scoreedit *edit, av_tick now, unsigned rate,
                 const av_input_sample *sample, uint8_t key)
{
    return av_scoreedit_init(edit, now, rate,
                             av_input_merge(sample, AV_JOY_BOTH), key);
}

/* Call once per input sample. True delivers the result exactly once. */
bool update_entry(av_scoreedit *edit, av_tick now,
                  const av_input_sample *sample, uint8_t key)
{
    return av_scoreedit_update(edit, now,
                               av_input_merge(sample, AV_JOY_BOTH), key);
}
```

Supply the current merged **levels**, not accumulated edges, and the
current ASCII key or zero when up. Use the same selection throughout.
Pass the entry sample to initialization: buttons already down are gated
individually until release; an unchanged key is ignored. Represent a
release between two presses of the same key. The nominal rate is 1…255
raw ticks/s (e.g. 120 for a 60 Hz VBlank signal). A null editor or invalid
rate returns `false` without changing the state.

The initial value is `AAA` at position 0. Treat the fields as read-only.

| Input | Effect |
|---|---|
| Up / Down | Cycle forward / backward through `AV_SCORES_ALPHABET`, including space. |
| Left / Right | Move between positions 0…2 with wrap. |
| Fire or Space | Advance one cell. On the third cell, accept. Both fire bits together count once. |
| Printable initial | Replace the current cell, uppercase ASCII letters, advance unless already at the last cell. |
| Enter (`0x0D`) | Accept immediately at any position. VDP `0x0A` is cursor down. |

Space in the shared keyboard mask is already Fire 1, so it is not also
typed. To enter a literal space, cycle to it or supply ASCII space without
the Fire 1 bit. Enter takes priority over direct input, which takes priority
over mask actions. For combined mask edges the order is move, change, fire.
Only directions repeat, after 36 ticks and then every 10 ticks (the games'
18 and five two-tick updates). Use a fresh poll for each observed change.

`av_scoreedit_remaining(edit, now)` returns ticks left, zero after completion.
The deadline is 15 nominal seconds from entry or the last edit, move,
advance or repeat. Polling, release and ignored keys do not extend it.
At or beyond the deadline the current initials are accepted **before**
processing new actions. Use the [24-bit elapsed-time contract](clock.md).

On the one `true` update, `status` is `AV_SCOREEDIT_CONFIRMED` or
`AV_SCOREEDIT_TIMEOUT`. Subsequent updates return `false` and preserve
the result. The game can pass `edit->initials` directly to
`av_scores_insert(table, score, edit->initials)`. These are three bytes,
not a C string. Check the returned rank and handle persistence separately.

## Optional vector view

```c
#include <agonvec/scoreedit_view.h>

bool draw_entry(av_plot_writer *writer, const av_display *display,
                const av_scoreedit *edit, uint32_t score, av_tick now)
{
    return av_scoreedit_draw(writer, display, edit, score, now);
}
```

Pass an initialized [display](display.md) and [writer](plot.md). The helper
uses the current drawing colour, centers the page for 4:3 or 16:9, pads
the score to at least six digits, marks the active cell with a caret and
rounds remaining seconds up. It appends PLOT bytes only. The caller
chooses when to clear, redraw and present, typically when the initials,
cursor or displayed second changes.

`AV_SCOREEDIT_VIEW_BYTES` (4,542) free bytes suffice for a full page.
Smaller spans can work; `false` preserves the committed list and pen,
although unused bytes may change. The editor occupies 20 bytes on ADL.
The view needs no persistent state.
