# Display geometry

Select `display` and include [`<agonvec/display.h>`](../include/agonvec/display.h).
Initialize one `av_display` per layout with `av_display_init(&d, aspect)`.
Use an `av_aspect` constant or the resolved `config.aspect.value`. The
header supplies the types without linking the resolver. A null destination,
`AV_ASPECT_UNSET` or any unsupported value returns `false` without changing
the profile. After success, `av_display_aspect(&d)` returns the selected
aspect. Treat the profile as read-only.

## Raster and local distances

Both profiles use `AV_DISPLAY_WIDTH` = 640 and `AV_DISPLAY_HEIGHT` = 480.
Pixel coordinates start at the top left, X increasing rightwards, Y downwards.
Valid pixels are X = 0…639, Y = 0…479. The display aspect describes how the
same raster appears on the screen. It does not set a video mode or define
world dimensions. See [VDP mode transitions](vdp.md#externally-synchronized-mode-transitions)
for separate mode, pixel-coordinate and cursor writes.

| Aspect | `av_display_dx(&d, dx)` | `av_display_dy(dy)` |
|---|---|---|
| `AV_ASPECT_4_3` | `dx` | `dy` |
| `AV_ASPECT_16_9` | nearest integer to `3 × dx / 4`, ties away from zero | `dy` |

On a stretched display, shorten **local** horizontal distances to preserve
proportions. For example, offsets `0, ±1, ±2, ±3, ±4, ±5, ±6` become
`0, ±1, ±2, ±2, ±3, ±4, ±5`. Never scale the raster anchor itself.
`av_display_x(&d, ax, dx)` adds the corrected distance to `ax`;
`av_display_y(ay, dy)` adds `dy` to `ay`. Both return unclipped raster
coordinates. The vertical functions need no profile.

## Anchors

Use `av_display_anchor(start, extent, alignment)` on either axis. It works
in the supplied units and does not apply aspect correction. The interval is
half-open: `[start, start + extent)`.

| Alignment | X / Y | Result |
|---|---|---|
| `AV_ANCHOR_START` | left / top | `start` |
| `AV_ANCHOR_CENTER` | middle / middle | `start + floor(extent / 2)` |
| `AV_ANCHOR_END` | right / bottom | `start + extent` (exclusive) |

The full raster has center `(320,240)` and end `(640,480)`. Subtract one
from the end for the last pixel of a nonempty interval. A span of width
5 starting at 10 has center 12 and end 15; width 6 gives center 13 and
end 16. Zero extent gives the same position for all three anchors.

For an element of logical width `w`, subtract its logical anchor
`av_display_anchor(0, w, alignment)` from each local point **before**
correcting the offset. This places the selected part of the element at
the desired raster anchor. Do the same vertically. For relative drawing,
take differences of the resulting positions.

### Input bounds

Use native `int` values. The caller supplies starts and local offsets
in −32768…32767, extents in 0…65535 and one of the listed alignments.
An anchor returned by `av_display_anchor` is in −32768…98302; this is
also the allowed range for `ax` and `ay`. Final positions can reach
−65536…131069. Check these bounds when constructing expressions, and check
the narrower signed 16-bit range before handing a result to PLOT. The
geometry functions do not clamp, narrow or validate each point.

## Common origin, independent positions

```c
#include <agonvec/display.h>

/* Resolve d once with av_display_init. Here i is in 0..9. */
int cell_x(const av_display *d, int i)
{
    int right = av_display_anchor(0, AV_DISPLAY_WIDTH, AV_ANCHOR_END) - 8;
    return av_display_x(d, right, -148 + i * 15);
}
```

The first four positions are `484, 499, 514, 529` at 4:3 and
`521, 532, 543, 555` at 16:9. Adding a rounded stride of 11 would give
554 for the fourth wide position. Computing from the shared anchor works
even when earlier positions are skipped. Precompute fixed positions once
per profile when they are reused.

## Example with the optional PLOT writer

Select `display plot` for this example. The line is centered on the raster
and spans 128 logical units. All endpoints fit the [PLOT contract](plot.md).

```c
#include <agonvec/display.h>
#include <agonvec/plot.h>

bool center_line(av_plot_writer *w, const av_display *d)
{
    int x = av_display_anchor(0, AV_DISPLAY_WIDTH, AV_ANCHOR_CENTER);
    int y = av_display_anchor(0, AV_DISPLAY_HEIGHT, AV_ANCHOR_CENTER);
    return av_plot_line(w, av_display_x(d, x, -64), y,
                        av_display_x(d, x, 64), y, AV_PLOT_DIRECTED);
}
```

Only the writer appends commands. The consumer owns the buffer and submission.
