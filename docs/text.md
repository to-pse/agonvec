# Direct vector text

Select `text` and include [`<agonvec/text.h>`](../include/agonvec/text.h).
The build adds [font](font.md), [display](display.md) and [plot](plot.md).
Text appends PLOT commands to a caller's initialized `av_plot_writer`.
The caller selects the drawing color and owns list submission and reuse.

## Example

```c
#include <agonvec/text.h>

/* Append a title to an existing list. The caller supplies the buffer. */
av_text_result append_title(av_plot_writer *w, const av_display *display)
{
    av_text_size title;
    if (!av_text_prepare(&title, display, 72)) return AV_TEXT_RANGE;
    const av_text_layout at = {
        .x = 320, .y = 32, .dx = 0,
        .horizontal = AV_ANCHOR_CENTER, .vertical = AV_ANCHOR_START,
        .policy = AV_TEXT_SKIP_EXTRA
    };
    static const char name[] = "AGONZONE";
    return av_text_write(w, &title, &at, name, sizeof name - 1);
}

bool build_title(uint8_t *buffer, size_t capacity, size_t *used)
{
    av_display display;
    av_plot_writer w;
    *used = 0;
    if (!av_display_init(&display, AV_ASPECT_16_9) ||
        !av_plot_init(&w, buffer, capacity) ||
        append_title(&w, &display) != AV_TEXT_OK) return false;
    *used = av_plot_size(&w);  /* 294 bytes with an initially unknown pen */
    return true;
}
```

For repeated output keep `av_text_size` across calls. `av_text_prepare`
accepts an initialized display and a height from 6 to 72. It returns `false`
for unsupported heights, preserving the previous size. It copies the profile
and prepares the [font metrics](font.md#metrics) and five X and seven Y
coordinates. Use `size.metrics` for independent measurements. Reprepare
when the height or aspect changes. Treat the prepared values as read-only.

## Glyphs and lines

`av_text_glyph(w, &size, av_font_lookup(c), x, y)` takes a **raster**
top-left origin. It consumes a copy of the lookup result. A null result
is a successful no-op. For substitution pass the result of looking up `?`.
The space path is empty. Supply a start cursor, not a cursor mid-stroke.

`av_text_write(w, &size, &at, text, length)` accepts an explicit span of
0…255 bytes. It measures once, then visits each byte once. Include any
leading and trailing spaces; exclude a string's terminator. An embedded
NUL is a missing character. An empty span may use a null text pointer.
Spaces and skipped characters keep their advance without moving the pen.

| `at.policy` | Missing character | Comma and semicolon |
|---|---|---|
| `AV_TEXT_SKIP` | Leave blank | Draw |
| `AV_TEXT_QUESTION` | Draw `?` (AGONOIDS) | Draw |
| `AV_TEXT_SKIP_EXTRA` | Leave blank | Leave blank (AGONZONE) |

`at.x` and `at.y` are the fixed raster anchor. `at.dx` is a logical X
displacement of the alignment point from that anchor, normally zero.
Use `AV_ANCHOR_START`, `AV_ANCHOR_CENTER` or `AV_ANCHOR_END` on both axes:
left, middle, right and top, middle, baseline respectively. The baseline
is the bottom boundary of the logical cell. Alignment uses the full
logical extent, independent of the visible strokes.

For cell `i`, the logical X offset is `at.dx + av_font_offset(width,
at.horizontal) + i * size.metrics.advance`. The implementation advances
this **unrounded** offset. It calls `av_display_x` relative to `at.x`
for each visible cell. Y is `at.y + av_font_offset(height, at.vertical)`.
To keep an off-center column relative to the screen midpoint, use
`at.x = 320` and `at.dx = column_x - 320`.

At height 32, `GAME OVER` has width 245. With anchor X = 320 and center
alignment, `dx = 0` gives 198 at 4:3 (AGONZONE). For AGONOIDS full-screen
centering, use the [free-space midpoint](font.md#alignment-and-aspect)
as a left anchor: X = 197, `dx = 0`, `horizontal = AV_ANCHOR_START`.

## Rounding and pen

Grid coordinates are scaled as `floor(grid * height / 6)`. In 16:9 the
local X is then corrected **separately** from the cell origin, as in
AGONZONE. For example, an origin offset of 1 and scaled local X of 2 give
`round(3/4) + round(6/4) = 3`, not `round(9/4) = 2`. No phase table or
per-point scaling division is needed. The 4:3 transformation is identity.

The first point after a lift or at glyph start is an absolute MOVE unless
the writer already knows that position. Subsequent points are absolute
DRAWs, in order. With the bounded writer these take the same six bytes as
relative lines without having to reconstruct and check the endpoint.

For a dot, let `(cx, cy)` be its scaled raster position at grid X = 2.
Below height 32 a single absolute pixel ends at `(cx, cy)`. At 32 and
above, move to `(cx-1, cy-2)` and fill by relative `(2,2)` in 4:3 or
`(1,2)` in 16:9. The 3×3 or 2×3 fill ends at its **bottom right**,
`(cx+1, cy)` or `(cx, cy)`. The next stroke uses this actual endpoint.

## Limits and failure

Pass valid pointers, the listed enum values and native `int` positions
and displacements in −32768…32767. Keep the text, layout, prepared size
and writer separate from the output storage. There is no screen clipping.

| Result | Meaning |
|---|---|
| `AV_TEXT_OK` | The entire append succeeded. The writer describes the actual final pen, unchanged if no commands were emitted. |
| `AV_TEXT_RANGE` | Length exceeds 255, a visible cell's local X origin exceeds the signed 16-bit display range, or the scaled cell including its far edges does not fit signed 16-bit PLOT coordinates. |
| `AV_TEXT_FULL` | A command would not fit. No automatic flush. |

The cell bounds check is conservative, even for narrow glyphs. It applies
to every non-null single-glyph call and to drawn cells in a line. Errors
are reported in traversal order. On either error **the whole call is
rejected**: previous bytes, length and pen remain valid. Spare bytes beyond
the committed length may have changed; never submit them. Retry the entire
call after making room. If the empty buffer is too small, split at cell
boundaries using the original logical alignment and origin.

`AV_TEXT_MAX_GLYPH_BYTES` is 102 (17 commands for `8`). The conservative
line bound is `length * AV_TEXT_MAX_GLYPH_BYTES`, at most 26,010 bytes.
An exact fit succeeds. On ADL a prepared size occupies 16 B, a layout
18 B. Each public append uses one local 16 B writer copy, including for a
whole line. No output copy, glyph workspace or heap allocation is required.
