# Vector font and single-line metrics

Select `font` and include [`<agonvec/font.h>`](../include/agonvec/font.h).
The module supplies constant strokes and logical measurements. It uses
[display anchors](display.md#anchors) inline, with no other module to link.

## Characters and paths

The 48 entries are `A`–`Z`, `0`–`9`, space and `.-!?*/:^&,;`.
`av_font_lookup(c)` returns a borrowed `av_glyph` cursor into constant
storage, or `NULL` for any other byte (including NUL). Space is present
with an empty path. Copy the cursor to traverse the same path independently.
Do not index, modify or free the path.

Pass a valid cursor and writable `av_font_point` to
`av_font_next(&cursor, &point)`. It returns an `av_font_event`:

| Event | Meaning |
|---|---|
| `AV_FONT_POINT` | Start a stroke at `(point.x, point.y)` if the pen is up; otherwise continue to this point. |
| `AV_FONT_LIFT` | Lift the pen. No coordinates. |
| `AV_FONT_DOT` | An isolated centered dot at `(2, point.y)`, not a connecting segment. |
| `AV_FONT_END` | End of glyph. No coordinates. Repeated reads return the same event. |

Start each glyph with the pen up. Only `POINT` and `DOT` write coordinates.
The top-left origin is `(0,0)`; X increases rightwards and Y downwards.
The grid spans `AV_FONT_GRID_WIDTH` = 4 by `AV_FONT_GRID_HEIGHT` = 6 units.
Vertices include both endpoints: X = 0…4, Y = 0…6. The baseline is row 6,
even for glyphs whose strokes end above it. A dot's row locates its lower
edge; the drawing code chooses its shape.

Choose missing-character behavior once per cell. AGONOIDS uses `?`;
AGONZONE skips the geometry. Both keep the cell. For the exact AGONZONE
repertoire, also skip `,` and `;`, which occur only in the AGONOIDS font.

```c
#include <agonvec/font.h>

/* Count visible path points, including dots, with AGONOIDS substitution. */
unsigned point_count(char c)
{
    av_glyph g = av_font_lookup(c);
    if (!g) g = av_font_lookup('?');
    unsigned n = 0;
    av_font_point p;
    av_font_event event;
    while ((event = av_font_next(&g, &p)) != AV_FONT_END)
        if (event != AV_FONT_LIFT) ++n;
    return n;
}
```

## Metrics

Pass non-null pointers. Call `av_font_init(&m, h)` once per height and
reuse the resulting `av_font_metrics`. Heights from `AV_FONT_MIN_HEIGHT`
(6, one logical unit per grid step) through `AV_FONT_MAX_HEIGHT` (72, the
largest current title) are accepted. To reproduce the AGONOIDS size bank,
map requests other than 12, 20, 32 and 48 to 12 **before** initialization.

`av_font_measure(&m, n, &extent)` takes the number of cells, 0 through
`AV_FONT_MAX_LENGTH` (255). Supply the byte count without the terminating
NUL, including leading and trailing spaces and missing characters. Neither
operation scans text. Invalid heights or lengths return `false` without
changing the destination. Use only successfully initialized metrics.

| Logical quantity | Value |
|---|---|
| `m.height`, baseline from top | `h` |
| `m.width` | `floor(4h/6)` |
| `m.advance` | `floor(5h/6) + 2` |
| Gap between successive logical glyph spans | `m.advance - m.width` |
| `extent.width`, `extent.height` for `n > 0` | `(n - 1) * m.advance + m.width`, `h` |
| Empty line | 0 by 0, no cells |
| `av_font_cell_x(&m, i)` | `i * m.advance` from the line's left edge; require `0 <= i < n` |

The advance is at most 62; the last possible origin is 15,748 and the
maximum width is 15,796. Length is checked as `size_t` before narrowing.
Check the index before converting it to `uint8_t`. These dimensions are
distances, not counts of covered pixels. A vertex may lie on the right or
bottom boundary of the logical span.

## Alignment and aspect

`av_font_offset(extent, alignment)` returns the signed logical displacement
from an anchor to the line origin. Pass the measured width for X and height
for Y. `AV_ANCHOR_START` gives 0 (left/top), `AV_ANCHOR_CENTER` gives
`-floor(extent/2)` and `AV_ANCHOR_END` gives `-extent` (right/baseline).
The end is the exclusive layout boundary, not the last pixel.

```c
#include <agonvec/font.h>

/* Measure once. Position a centered line relative to a fixed baseline. */
bool prepare_line(unsigned height, size_t count, av_font_metrics *m,
                  av_font_extent *size, int *left, int *top)
{
    if (!av_font_init(m, height) || !av_font_measure(m, count, size))
        return false;
    *left = av_font_offset(size->width, AV_ANCHOR_CENTER);
    *top = av_font_offset(size->height, AV_ANCHOR_END);
    return true;
}

/* With an initialized display profile and i < count. */
int raster_origin(const av_display *d, int anchor, int left,
                  const av_font_metrics *m, uint8_t i)
{
    return av_display_x(d, anchor, left + av_font_cell_x(m, i));
}
```

Use `av_display_y(baseline, top)` for Y. Correct each complete logical
X offset from the same raster anchor, even when skipping cells. Never add
rounded advances. For a sequential traversal, advancing an **uncorrected**
logical offset by `m.advance` is exact. Keep any additional offsets within
the [display input bounds](display.md#input-bounds).

At height 32, `GAME OVER` has width 245. Aligning the text midpoint to
320 gives X = 198 in 4:3 (AGONZONE). AGONOIDS centers the *free space*
on full-screen lines: for `width <= 640`, use
`av_display_anchor(0, 640 - width, AV_ANCHOR_CENTER)` to get X = 197.
Its score columns use the text midpoint instead.

## Implementation cost

The internal encoding uses one byte per event including lift and end.
Coordinates share a byte with a dot flag. Two streams let a 63-byte ASCII
index hold one-based byte offsets with zero for holes. This avoids linear
search and a pointer table. The encoding is private and may change.

With agondev 0.23 `-Oz`, `font.o` has 240 B of code and 426 B of constants
(363 B paths plus index), with no writable static data. One cursor takes
3 B, a point 2 B, metrics 3 B and an extent 3 B. The decoder and alignment
helpers are inline; budget their code at the call site. The ADL test uses
one 77 B decoder body. No glyph-sized scratch buffer is needed.
