# Timing with MOS ticks

| Need | Header | Selection |
|---|---|---|
| Intervals and timeouts | [`<agonvec/clock.h>`](../include/agonvec/clock.h) | Header only |
| MOS sample on ADL | [`<agonvec/mos_clock.h>`](../include/agonvec/mos_clock.h) | Header only; SDK startup initializes `sys_vars` |
| Fixed simulation steps | `<agonvec/clock.h>` | `clock` |
| Frame and step rates | [`<agonvec/stats.h>`](../include/agonvec/stats.h) | `stats`, independent of `clock` |

Only `av_mos_now()` reads time. Take a sample once and pass it to the
operations that need it. Another explicit sample is useful for measuring
work. The library does not wait, render or run the simulation.

## What a tick means

MOS 3.0.2 increments the 32-bit `SYSVAR.time` by **two per VBlank**.
One volatile ADL load reads the low 24 bits. A VBlank interrupt cannot
split that sample across instructions. The counter advances independently
of frame submission or confirmation. It depends on the VBlank signal and
interrupt service; a stalled source cannot time out its own failure.

The games use a nominal **120 ticks/s** for a 60 Hz signal. One tick is
then 1/120 s in the arithmetic, but the observable resolution is two ticks,
about 16.7 ms. At 50 Hz the corresponding values are 100 ticks/s and 20 ms.
The SDK's `CLOCKS_PER_SEC` of 100 does not establish a universal refresh
rate. Choose the rate for the target. Fab CLI synthesizes vsync; emulator
timings do not measure hardware performance.

`av_tick` is a modular timestamp: native 24 bits on ADL, `uint32_t` on
host with the same low-24-bit difference. One revolution is 16,777,216
ticks (about 38.84 hours at 120 ticks/s). `av_elapsed(now, start)` works
across zero provided the actual span is less than one revolution. Use
`0…AV_TICK_MAX` (16,777,215) for synthetic samples and intervals. Since
MOS advances by two, the largest observable difference and timeout is
16,777,214 ticks. Odd deadlines below it expire at the next even difference.

Keep the gap between active clock samples below one revolution. Check
timeouts and statistics **before a complete revolution from their start**.
Leave room between a deadline and wrap for at least one poll. Expiry is
not latched. After a longer gap reset rather than guessing how many wraps
occurred. A paused clock can resume after any length of time.

## Inactivity and measurement

```c
#include <agonvec/clock.h>

/* Initialize *last to the entry sample before the first call. */
bool idle(av_tick *last, av_tick now, bool interaction)
{
    if (interaction) av_restart(last, now);
    return av_expired(now, *last, 15u * 120u);
}
```

Here 15 nominal seconds are 1,800 ticks. `av_expired` includes the
deadline; a zero interval is immediately expired. `av_remaining` returns
ticks left, or zero at and after the deadline. `av_restart` replaces a
caller-owned timestamp. For a measurement use `av_elapsed(end, begin)`.

## Fixed simulation, variable rendering

```c
#include <agonvec/mos_clock.h>

void update_game(void);
void draw_game(void);

/* Initialize once with av_clock_init(&sim, av_mos_now(), 2, 8). */
void play_sample(av_clock *sim, av_tick now, bool draw)
{
    uint8_t due = av_clock_advance(sim, now);
    for (uint8_t i = 0; i < due; ++i) update_game();
    if (draw) draw_game();  /* Also possible with zero updates. */
}

void pause_play(av_clock *sim)
{
    av_clock_pause(sim);
}

void resume_play(av_clock *sim, av_tick now)
{
    av_clock_resume(sim, now);
}
```

`av_clock_init(&sim, now, interval, limit)` accepts **1…255 ticks per
step** and **1…255 steps per call**. A null clock or out-of-range setting
returns `false` without changing the state. Other operations require an
initialized clock. Use independent objects for independent timelines.
Treat the fields as read-only.

Both games consume two ticks per update, nominally 60 updates/s at
120 ticks/s. The API accepts exact tick intervals only. For a requested
whole-number rate, first check that it is positive, divides the source
rate exactly and gives an interval in range. Do not silently round a
fractional interval. A three-tick interval on a two-tick source still
works: the retained phase accounts for the uneven sample spacing.

The result is the number due, capped at `limit`. Excess whole steps are
discarded. `sim.limited` is true only when the last advance discarded at
least one step. `sim.phase` is the remaining tick count, always less
than `interval`. For example, 47 ticks at interval 20 yield two steps
and phase 7. With limit 1 the result is one step, phase 7 and `limited`
true. The dropped step is not owed on the next call.

Pause freezes the last accounted sample and keeps the phase. To charge
time up to the pause, advance first. Advances while paused return zero.
Resume rebases to `now` without charging paused time. Repeating pause or
resume is harmless. `av_clock_reset(&sim, now)` discards phase and debt,
clears `limited` and retains settings and pause state.

## Optional statistics

```c
#include <agonvec/stats.h>

/* Initialize once with av_stats_init(&stats, now, 120). */
bool record(av_stats *stats, av_tick now, bool rendered, uint8_t completed,
            av_stats_window *window)
{
    return av_stats_update(stats, now, rendered, completed, window);
}
```

`av_stats_init` accepts a non-null state and 1…255 nominal ticks/s.
Failure leaves the old state intact. Reinitialize to exclude an inactive
period. Otherwise statistics measure elapsed time even during simulation
pause. Supply an initialized state, a separate writable window and the
number of **completed** updates (0…255), not the number offered. Count
one frame by passing `true`. Choose one event consistently: rendered,
submitted or confirmed. None proves physical scanout.

The closing sample belongs to the current window. Before one nominal
second has elapsed, the function returns `false` and leaves the output
alone. At or after that point it returns `true`, publishes `elapsed`,
`frames`, `steps`, `fps10`, `steps10` and `saturated`, and starts a new
window at `now`. Rates are tenths per second, rounded down using the
actual elapsed ticks. Counters saturate independently at 65,535 and
flag lost events. A flagged rate is a lower bound. No history is kept.
This follows the AGONOIDS elapsed-window convention. AGONZONE's exact
confirmed-frame bins and extended session totals remain game-specific.

Deterministic [benchmark runs](benchmark.md) use the existing step budget
and completion calls directly. Never gate or drop those updates with the
real-time clock. You can still sample elapsed time for reporting.

## ADL cost

agondev 0.23 `-Oz`: 3 bytes per tick, 8 per `av_clock`, 11 per `av_stats`
and 14 per `av_stats_window`. `clock.o` uses 310 bytes of code, `stats.o`
380, neither has static data. The inlined MOS read uses two instructions
in the measured loop. The arithmetic modules need no MOS or VDP access.
