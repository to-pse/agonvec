# Text fields, resident glyphs and score pages

Select modules in `AGONVEC_MODULES` and use `AGONVEC_CPPFLAGS` for **all**
translation units, including the consumer. `AGONVEC_TEXT_RESIDENT` changes
the field layout. The existing [direct text API](text.md) works independently.

| Selection | Adds | Purpose |
|---|---|---|
| [`text_fields`](../include/agonvec/text_fields.h) | `text` | Prepared text and unsigned decimal fields |
| [`text_resident`](../include/agonvec/text_resident.h) | `text_fields`, `resident` | Optional VDP glyph banks, alongside direct fields |
| [`scores_view`](../include/agonvec/scores_view.h) | `scores`, `text_fields` | A common highscore page |

## Fields

Zero-initialize an `av_text_field` and share it across strings of the same
height, aspect and output method. It holds a prepared `av_text_size` (16 B
on ADL) and, when `text_resident` is selected, a 9 B bank. Initialize a
direct field with `av_text_field_init(&field, &display, height)`.

`av_text_field_write(w, &field, &layout, data, length)` uses the same
0…255 byte spans, [metrics](font.md), anchors, missing-character policy
and coordinate limits as `av_text_write`. Spaces and skipped bytes occupy
cells but emit nothing. `AV_TEXT_QUESTION` substitutes `?` for unsupported
bytes. `AV_TEXT_SKIP_EXTRA` also skips comma and semicolon.

`av_text_field_number(w, &field, &layout, value, minimum)` writes a
`uint32_t` in decimal with at least `minimum` digits (0…10), padding with
zeroes on the left. Zero always has a digit. A wider number grows to fit;
no digits are truncated. Align scores with `AV_ANCHOR_END` and use a
minimum of 2 for a countdown.

Both functions return `AV_TEXT_OK` on success. `AV_TEXT_FULL` indicates
insufficient writer space. `AV_TEXT_RANGE` includes an invalid minimum,
an unavailable bank or a required glyph outside the selected subset.
Failure preserves the committed list and pen; unused bytes may change.

## Resident setup

Follow [resident setup and cleanup](resident.md). Enter mode 129 first
and prepare one disjoint bank per height and aspect. The final parameter
is one of these counts:

| Count | IDs | Characters |
|---|---:|---|
| `AV_TEXT_DIGITS` | 10 | `0`…`9` |
| `AV_TEXT_CORE` | 45 | Digits, `A`…`Z` and `.-!?*/:^&` |
| `AV_TEXT_ALL` | 47 | Core plus `,;` |

```c
#include <agonvec/text_resident.h>

/* The caller owns a zero-initialized field and an active transport. */
bool prepare_digits(av_text_field *digits, av_vdp *v, const av_display *display)
{
    return av_text_resident_init(digits, v, 6000, display, 12, AV_TEXT_DIGITS);
}

av_text_result append_score(av_plot_writer *w, const av_text_field *digits,
                            uint32_t score)
{
    const av_text_layout at = {632, 8, 0, AV_ANCHOR_END, AV_ANCHOR_START, AV_TEXT_SKIP};
    return av_text_field_number(w, digits, &at, score, 6);
}
```

`av_text_resident_init` checks ownership and length. Clear the hidden
page after its literal probes. Alternatively, call
`av_text_resident_init_exclusive(digits, v, 6000, display, 12, AV_TEXT_DIGITS)`
only when the caller reserves all ten IDs until release and may overwrite
their contents. [Exclusive setup](resident.md#exclusive-setup) skips
all probes. Its GP does not verify that any glyph exists or is correct.

Both initializers share the [bank-free encoder](text.md#bank-free-relative-programs)
and convert commands to relative PLOTs in place, one glyph at a time.
`text_resident` alone omits the public relative writers. Both initializers require
one final GP exchange before use. Each visible character then costs
12 bytes: an absolute MOVE and a CALL. Only the cell origin is transformed
at draw time. The glyph uses the current graphics colour. The actual VDP
pen ends at the same endpoint as direct text, including the bottom right
of a large dot. The writer marks its prediction unknown after CALL.

Keep the field and bank alive until all uses have been submitted. Check
`av_resident_release(&digits->bank)` even after partial setup. Release
before changing size or aspect. A transport failure rules out replay.

### Reusing unchanged text

The caller can keep a caption and its writer checkpoint in one buffer.
After submission, start the next update from that checkpoint and append
the new score over the old suffix. Save the resulting length with the
value; when nothing changes the whole span can be reused. No glyph data
or caption needs copying. A prepared list containing CALLs remains valid
only while its bank remains ready and unchanged. Reusing CPU bytes still
costs wire bytes when resubmitted. The game decides when a page needs
redrawing. See [the comparison program](../tests/interactive/texttest.c).

## Highscore page

```c
#include <agonvec/scores_view.h>

bool append_table(av_plot_writer *w, const av_display *display, const av_scores *scores)
{
    av_text_field title = {0}, body = {0};
    return av_text_field_init(&title, display, 32) &&
           av_text_field_init(&body, display, 12) &&
           av_scores_draw(w, scores, &title, &body);
}
```

Prepare the fields once for repeated use. Either or both can instead be
resident (`AV_TEXT_CORE` suffices). Use height 32 for the title and 12 for
headings and rows, with matching aspects. The view borrows an initialized
[`av_scores`](scores.md). It shows up to ten places, bounded by capacity,
using `---` and `------` beyond the occupied prefix. Three-byte initials
need no terminator. Scores are right aligned with at least six digits.
The page shares the title height and centre of the [initials editor](scoreedit.md).

Choose the graphics colour before drawing. The function neither clears
nor presents the page. It returns `false` without committing partial
output on failure. `AV_SCORES_VIEW_BYTES` (16,728 B) is a conservative
bound for any combination. `AV_SCORES_VIEW_RESIDENT_BYTES` (1,968 B)
suffices for two resident fields.

## Visual check

Build `make texttest`, copy `build/adl/release/texttest.bin` to the SD
directory, and run `RUNBIN texttest.bin` in graphical Fab. The test uses
IDs `0x5600`…`0x565D`. It checks a white pixel on both pages by drawing
the marker on each side of a swap before one flushed query.

| Key | View or action |
|---|---|
| `1` | Direct on the left, resident on the right, two sizes and a changing score |
| `2` / `3` | The same full top ten, direct / resident |
| `4` | Existing initials editor, shown as a static example |
| `A` | Switch 4:3 ↔ 16:9 and rebuild the two banks |
| Esc | Release both banks and return to MOS |

Compare strokes, dots, spacing, score alignment and the ten-digit first
row in both aspects. The editor example does not save scores.
