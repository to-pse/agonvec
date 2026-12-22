# Direct PLOT lists

Select `plot` in `AGONVEC_MODULES` and include
[`<agonvec/plot.h>`](../include/agonvec/plot.h). The module writes bytes
to memory. The consumer controls submission, ordering and buffer lifetime.

## Writer contract

`av_plot_init(&w, data, capacity)` starts an empty list with an unknown
pen. Provide an `av_plot_writer` and a separate writable byte array that
outlives its use by the writer. Initialization rejects null pointers and
capacities above `PTRDIFF_MAX` without changing the writer. Zero capacity
with a valid pointer is allowed. Each writer has its own state.

The list starts at `w.data` and contains `av_plot_size(&w)` bytes. Treat
the fields as read-only: `next` is the next free byte and `end` is the
exclusive limit. `w.x` and `w.y` describe the **predicted** pen at the end
of the list only when `w.known` is true. They do not report VDP progress.

For an initialized writer each append returns `true` on success or `false`
if the whole operation will not fit. On failure **all bytes, length and
pen state remain unchanged**. Exact fits succeed. There is no implicit
flush, allocation, coordinate conversion, scaling or clipping.

## Commands

Use the listed enum values. Coordinates and deltas are native `int` for
efficient ADL arithmetic. The caller must supply values in **−32768…32767**;
the writer does not validate inputs on each call. Each PLOT occupies six
bytes: `25, mode, x_lo, x_hi, y_lo, y_hi` (signed 16-bit components,
least significant byte first).

| Append | `AV_PLOT_MOVE` | `AV_PLOT_DRAW` | Pen afterwards |
|---|---|---|---|
| `av_plot_absolute(&w, op, x, y)` | 4 | 5 | Known at `(x,y)` |
| `av_plot_relative(&w, op, dx, dy)` | 0 | 1 | Previous position plus delta, if known and representable |

Relative commands are emitted even with an unknown origin. If either sum
leaves the signed 16-bit range the pen becomes unknown. Further relative
commands cannot recover it. An absolute command establishes a new known
endpoint; use MOVE first if the drawing origin matters.

For [vector text dots](text.md#rounding-and-pen), the same append functions
accept `AV_PLOT_PIXEL` (absolute `0x45`, relative `0x41`) and
`AV_PLOT_DOT_FILL` (absolute `0x65`, relative `0x61`). A pixel sets the pen
at the dot. For a fill, first position the pen at the upper left and give
the bottom right as the endpoint. Both commands follow the same capacity
and pen tracking rules as DRAW.

`av_plot_line(&w, ax, ay, bx, by, order)` draws one edge:

- `AV_PLOT_DIRECTED` always ends at B. With the pen at A, emit only DRAW B
  (6 bytes); otherwise emit MOVE A, DRAW B (12 bytes).
- `AV_PLOT_REVERSIBLE` also allows DRAW A alone when the pen is at B.
  In that case the pen ends at **A**. A subsequent relative operation
  starts there. Use directed edges for ordered paths.

An unknown pen always requires both commands. The writer never reorders
different edges.

## Example: build and reuse one buffer

```c
#include <agonvec/plot.h>

/* Application function: on success, bytes are submitted in order and
 * storage is free for reuse. */
bool submit(const uint8_t *bytes, size_t count);

bool draw_path(void)
{
    uint8_t bytes[18];
    av_plot_writer w;
    if (!av_plot_init(&w, bytes, sizeof bytes)) return false;
    if (!av_plot_line(&w, 10, 20, 40, 20, AV_PLOT_DIRECTED) ||
        !av_plot_relative(&w, AV_PLOT_DRAW, 0, -5)) return false;

    /* The 18-byte list ends at (40,15). */
    if (!submit(w.data, av_plot_size(&w))) return false;
    av_plot_reuse(&w);
    if (!av_plot_line(&w, 40, 15, 10, 20, AV_PLOT_DIRECTED)) return false;
    return submit(w.data, av_plot_size(&w));  /* just DRAW, 6 bytes */
}
```

After a no-space result, the consumer can submit the current list, reuse
the buffer and retry the rejected operation. An empty buffer must itself
be large enough for that operation.

| Function | Length | Pen | When to use |
|---|---|---|---|
| `av_plot_reuse(&w)` | Zero | Preserved | All bytes submitted, storage released, execution order guaranteed |
| `av_plot_invalidate(&w)` | Unchanged | Unknown | Intervening commands or other state changes make the pen uncertain |
| `av_plot_reset(&w)` | Zero | Unknown | Discard a list or restart with the same storage |

These operations do not erase bytes or synchronize with the device.
After a partial or failed send the consumer must restore stream integrity
before drawing again.
