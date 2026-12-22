# Resident VDP lists

Select `resident` and include [`<agonvec/resident.h>`](../include/agonvec/resident.h).
This adds [PLOT](plot.md) and [VDP transport](vdp.md). The caller owns a
zero-initialized `av_resident` (9 bytes on ADL) per contiguous ID range
and one shared `av_vdp`. Use the manifest's flags when compiling `vdp.c`.

## Choosing a bank

Reserve disjoint ranges for all VDP users, including other programs,
bitmaps and samples. Use one initialized transport and serialize all
operations. Initialize only a zeroed or successfully released bank.
Both initializers plan 1…255 consecutive IDs without sending anything.
The last must be below 65535: CLEAR on that ID clears *all* buffers.

| Initializer | Loading state | Ownership and verification |
|---|---|---|
| `av_resident_init(&bank, &v, first, count)` | `AV_RESIDENT_LOADING` | Checked claim and length probes. WRITE or COPY_REF. |
| `av_resident_init_exclusive(&bank, &v, first, count)` | `AV_RESIDENT_LOADING_EXCLUSIVE` | Caller guarantees exclusive ownership. Destructive WRITE only. |

Both use `av_resident_upload(&bank, data, n)` in ascending order. The
next ID is `first + bank.owned`. Prepare the entire readable block of
1…`AV_RESIDENT_MAX_BYTES` (4,719) bytes before calling. The limit keeps
checked probes above the scrolling bottom row and is the same for both
modes. The span is borrowed only during submission. Keep the bank and
transport alive until release.

Only the final upload or view requests and drains one GP for the bank.
Only after that succeeds does `bank.status` become `AV_RESIDENT_READY`,
allowing CALLs. Both modes use the same ready state and rendering path.
GP confirms command progress, not drawing completion; see [VDP](vdp.md).

## Checked setup on a hidden page

Enter mode 129 first. Use the default 80×60 scrolling text viewport,
normal text cursor, standard 8×8 font, paging off and no other cursor
queries. The probes **print literal bytes on the drawing page**. Clear
that page before presenting any frame, including a direct fallback.

Instead of uploading a block, `av_resident_view(&bank, ids, count, bytes)`
can create the next ID using COPY_REF. Pass little-endian `uint16_t` IDs
of earlier members of this bank, in order, and the expected expanded byte
length (same limit). Repetition is allowed. The VDP shares source blocks;
this is not a nested CALL. Do not clear, replace or modify any source
separately. Only call complete executable lists, not data fragments.

Before each claim, HOME and literal print (`0x9B`) must leave the text
cursor at home. CREATE of one byte must then advance a fresh probe by
exactly one cell. CREATE refuses existing IDs, including empty ones.
Only after this transition can the library clear its marker before WRITE
(which appends), or replace it with COPY_REF. A final cursor probe checks
length, not contents. This requires a compatible VDP and exclusive access;
it is not a lock against another producer.

## Exclusive setup

Use `av_resident_init_exclusive` only if the caller reserves **every ID
for the entire bank lifetime** and may destroy any existing contents.
The caller is responsible for collision avoidance. If ownership is
uncertain, use checked setup. There is no global registry or mode switch.

Each upload sends a combined CLEAR and WRITE header, then the original
data span. `owned` advances only after both writes return. No CREATE,
literal print, cursor request or HOME is sent. `av_resident_view` fails
before any I/O. A successful intermediate upload means submission only.
Even at `READY`, GP does **not** establish existence, length or contents
of any program. A dropped WRITE may go undetected.

## Example

```c
#include <agonvec/resident.h>

/* The caller has entered mode 129 and zero-initialized the bank. */
bool prepare(av_resident *bank, av_vdp *v)
{
    static const uint8_t stroke[] = {25, 1, 24, 0, 0, 0};  /* draw right */
    return av_resident_init(bank, v, 6000, 1) &&
           av_resident_upload(bank, stroke, sizeof stroke);
}

/* On a cleared page, with at least 24 bytes free in this writer. */
bool draw_pair(av_plot_writer *w, const av_resident *bank)
{
    return av_resident_at(w, bank, 6000, 100, 120) &&
           av_resident_at(w, bank, 6000, 300, 120);
}
```

Submit `w->data, av_plot_size(w)` with `av_vdp_send`. The caller decides
when to swap and request confirmation. After the last use, including a
partially completed setup, check `av_resident_release(bank)` before
leaving the mode. See the [interactive example](../tests/interactive/residenttest.c).

## Calls and graphics state

`av_resident_call(w, bank, id)` appends a six-byte CALL. `av_resident_at`
reserves twelve bytes for an absolute MOVE (signed 16-bit coordinates)
and CALL together. Neither operation sends, polls, allocates or copies
the program. Invalid IDs, incomplete banks and insufficient capacity
leave the writer and its bytes unchanged. For several calls that must
fit together, reserve the total upfront.

The program runs with the current graphics state. Its colour changes and
last pen position remain effective. The writer cannot infer that position,
so both calls invalidate its predicted pen. A relative DRAW still continues
from the **actual** VDP pen. Use an absolute MOVE to establish a known
origin when needed. Reset or invalidate other cached state affected by
the program. Keep synchronization, swaps, ownership and mode changes out
of uploaded lists.

## Failure and teardown

- Invalid arguments return `false` before claiming the next slot.
  `AV_RESIDENT_BUSY` means ownership was not established; `AV_RESIDENT_VERIFY`
  means the uploaded or referenced length did not match.
- Stop building on a local failure. On a healthy stream release the owned
  prefix before choosing direct output. Discard unsent CALLs first.
  Release enters `AV_RESIDENT_RELEASING`, drains pending GP, restores HOME
  only for unfinished checked setup and clears in reverse order (views
  before sources). One successful GP exchange sets `AV_RESIDENT_EMPTY`.
  Releasing an already empty bank is harmless and sends nothing.
- A timeout or unexpected echo blocks the stream. `AV_RESIDENT_TRANSPORT`
  and `vdp.status` record the failure. No retry, direct replay or further
  CLEAR is safe. Stop using all banks on that stream. `owned` counts
  checked claims or complete exclusive submissions not yet submitted for
  release. A partial packet, lost marker reply or lost final GP leaves
  VDP contents uncertain. Even with `owned == 0`, a failed bank cannot
  be reinitialized to bypass the error.

## Visual check

Run `make residenttest`, copy `build/adl/release/residenttest.bin` to the
SD directory and enter `RUNBIN residenttest.bin` in graphical Fab or on
the Console-8. The program uses ID `0x5641`. It checks GP and a white
pixel at (0,0), then draws three moving pairs in mode 129. The left column
is direct, the right uses the same resident shape three times. Compare
the outlines and the short bent trails issuing from their rear notches.
The middle row moves in the opposite direction. Expect `PIXEL: OK` and
`GP: OK`. Esc releases the buffer and returns to MOS. A failed check
prints the reason after leaving graphics mode.

Fab CLI's Fake VDP cannot run this visual check. The separate `res20`
test uses a buffer fixture and live GP instead.
