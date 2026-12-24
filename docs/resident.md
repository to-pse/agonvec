# Resident VDP lists

Choose a submission policy:

| Module | Storage on ADL | Completion |
|---|---|---|
| `resident` · [`resident.h`](../include/agonvec/resident.h) | 9 B per contiguous bank | Automatic GP on final upload and release. Includes [PLOT](plot.md) CALL helpers. |
| `resident_group` · [`resident_group.h`](../include/agonvec/resident_group.h) | 8 B per group + 7 B per range | [Externally fenced](#externally-fenced-groups), explicit ownership, prepared packets. No PLOT dependency. |

Both use **one** initialized [VDP transport](vdp.md) (8 B on ADL).
Serialize all users and reserve disjoint IDs across banks, groups and
other VDP resources. Use the manifest flags for every source. Both modules
share `resident_io.c` and the private cursor query; selecting the bank
alone does not link group management. There is no heap, global registry
or copy of the resident programs. The existing bank interface, layout,
limits and automatic synchronization still apply.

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

## Externally fenced groups

Available since **0.1.6**. Select `resident_group` and include
`<agonvec/resident_group.h>`. A group manages **submission**;
it has no implicit completion, READY transition or rendering path. Use
`av_resident_group_init(&g, &v, ranges, count)` on a zeroed or released
group. Supply 1…255 writable descriptors in ascending ID order, each
covering 1…255 consecutive IDs below 65535. Initialization validates the
entire plan before resetting the prefixes. It claims nothing. Keep the
descriptors and transport alive, exclusive to their owner and unmodified
until release. Never copy a live group.

```c
av_resident_group g = {0};
av_resident_range ranges[] = {
    {.first = 100, .count = 8, .mode = AV_RESIDENT_SOURCE},
    {.first = 108, .count = 1, .mode = AV_RESIDENT_CHECKED}, /* optional page */
    {.first = 120, .count = 4, .mode = AV_RESIDENT_SOURCE},
    {.first = 124, .count = 2, .mode = AV_RESIDENT_CHECKED}  /* views */
};
```

In this plan, 109…119 are inaccessible. Each range advances independently;
108 can be claimed after 125, or never. Use singleton ranges for any
independently scheduled IDs. The two private counters per range distinguish
the owned prefix from its filled prefix:

- `AV_RESIDENT_CHECKED` and `AV_RESIDENT_SOURCE`: claim the next ID with
  `av_resident_group_claim(&g, id)`. The [hidden-page requirements](#checked-setup-on-a-hidden-page)
  apply. The 0 → CREATE → 1 transition adds an owned marker. Fill it by
  WRITE or COPY_REF before claiming the next ID in that range. A marker
  is never a source. The optional trailing HOME is a separate
  `av_resident_group_home(&g)` call, also possible after a local conflict.
- Only a **filled SOURCE** slot with a lower ID in this group can appear
  in a COPY_REF list. Repeats and references across ranges are allowed.
  SOURCE slots cannot be replaced. `CHECKED` slots can be replaced without
  another claim but cannot serve as sources. This keeps release order
  independent of upload order without storing a dependency graph.
- `AV_RESIDENT_EXCLUSIVE`: reserve the whole range as for an exclusive
  bank. WRITE directly to the next ID or replace a filled one. Only a
  complete submission extends ownership. No claim, literal checks or
  references in either direction.

### Wire formats

All functions return `bool`. Borrow readable, immutable spans until return;
keep them separate from live state. Lengths and IDs on the wire are
little-endian 16-bit words. Each buffer command begins `23,0,0xA0,idLo,idHi,op`.

| Call after ownership checks | MOS writes |
|---|---|
| `av_resident_group_write(&g, id, block, size)` | One block: CLEAR (op 2), WRITE (op 0), length and **exactly** that many data bytes. Total 15…65535 B. |
| `av_resident_group_write_spans(&g, id, NULL, header, data, n)` | Combined 14 B CLEAR + WRITE header, then original data. |
| `av_resident_group_write_spans(&g, id, clear, header, data, n)` | Separate 6 B CLEAR, 8 B WRITE header, original data. |
| `av_resident_group_view(&g, id, block, size)` | One COPY_REF (op `0x19`), one or more source words, final `0xffff`. Total even, 10…65534 B. |

Before any output the library checks **both** WRITE target IDs, framing,
opcodes and length, or the view target, every source and the terminator.
Supply the stated fixed header sizes; payload semantics and safe executable
lists remain the caller's responsibility. Split payloads may be 1…65535 B.
`av_resident_group_verify(&g, id, n)` checks a filled checked slot by
literal print and cursor query. Use it only for lists known to fit the
literal viewport (1…4719 B); never print a large replay to test its size.
Individual point uploads may instead be checked together through a view.
Filled means submitted, not verified. Validate expanded lengths before
using commands that depend on them, including inline SETs.

### Completion and cleanup

An outstanding GP rejects group I/O without touching the stream. Complete
it explicitly, using the original U32 anchor and gate for a measured GP
([AV27 contract](vdp.md#optional-measured-fences)). Do this **before**
using a legacy bank or any other automatic sender too.

Choose the boundary and fence in the caller. For example, after all
required ranges have succeeded, restore HOME once if needed and call:

```c
av_vdp_fence f;
f.start = av_vdp_now();
bool complete = av_vdp_pixel_measured(&v, true, &f);
/* Only on success: elapsed = (uint32_t)(f.end - f.start). */
```

This sends one 3 B flush and one 7 B point request. Use the same sequence
once after submitting **all** releases. A page replacement can use just
WRITE, verify and HOME, relying on the caller's next normal boundary.
No group operation requests GP, drains, starts a clock for completion or
adds a drawing fence. The caller decides when a submitted program can run.

- An invalid argument or pending GP leaves the group intact. `LOADING`
  stays active across external fences. A failed claim (`AV_RESIDENT_BUSY`)
  or length mismatch (`AV_RESIDENT_VERIFY`) stops further setup. Discard
  unsent uses, restore HOME if needed and release the owned prefixes,
  including any confirmed but unfilled markers.
- `av_resident_group_clear(&g, id)` starts teardown and accepts only the
  highest owned ID. `av_resident_group_release(&g)` submits all remaining
  CLEARs in descending order and returns to `AV_RESIDENT_EMPTY`. This is
  submission only. Complete the selected external fence before reusing IDs
  or starting a new group. A local abort uses the same release path.
- After `AV_VDP_TIMEOUT` or `AV_VDP_MISMATCH` stop normal output. Only
  `av_resident_group_emergency(&g)` can still submit remaining CLEARs
  for that group. Like mode restoration this is best effort. Each returned
  CLEAR retires one owned ID, including during interrupted release. No
  unconfirmed CREATE, unused exclusive slot or already submitted CLEAR is
  included. No query, HOME, error reset or retry. A partial packet or lost
  reply leaves actual VDP state uncertain. The group is terminal
  (`AV_RESIDENT_TRANSPORT`); the shared transport retains the original
  fault. This exception does not apply to ordinary banks.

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
