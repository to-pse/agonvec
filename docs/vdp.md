# Ordered VDP transport

Select `vdp` and include [`<agonvec/vdp.h>`](../include/agonvec/vdp.h).
The module uses MOS and the inline [tick](clock.md) helpers. It has no
display-list storage. Give one `av_vdp` (8 bytes on ADL) exclusive use of
the stream, General Poll (GP) and point queries. Serialize all producers,
including audio and UI. Do not copy a live transport.

## Submission and buffer lifetime

Call `av_vdp_init(&v)` once with a valid object on a quiet channel, with
no outstanding answers. It samples the current MOS echo byte and sends
nothing. Pass the initialized object to all other calls.

`av_vdp_send(&v, data, length)` accepts a readable contiguous span of
**1…65,535 bytes**. A null pointer, empty span or excessive length returns
`false` before draining or writing and leaves the state intact. Skip empty
lists. MOS 3.0.2 tests only the low 16 bits of the length at RST 18h;
zero selects delimiter mode. Use separate ordered calls for larger lists,
choosing safe command boundaries. Binary zeroes within a span are fine.

| Event | Meaning |
|---|---|
| `send` returns `true` | One explicit-length `mos_puts` returned. MOS has consumed the caller's bytes; the storage can be overwritten immediately. |
| Last byte leaves the UART | No separate notification from `mos_puts`. It returns neither a byte count nor a transmission error. |
| GP echo observed | The VDP command processor reached that request. GP alone does not flush a drawing queue. |
| Point reply after explicit drawing flush | The VDP reached the query following the queue wait. The reply is a flag, not a numbered echo. |
| Swap `23,0,0xC3` | Requests a buffer switch in double-buffered mode. A following GP orders against that command. Neither signal measures physical scanout. |

Send direct lists or replay bytes from their original addresses. A resident
call is just a command on this stream; its referenced VDP storage has its
own lifetime. Keep complete control sequences together. Raw spans must not
issue independent GP or point queries.

## Example with a PLOT writer

Select `plot` too for this example. Reserve three extra bytes beyond the
writer's capacity to keep the final swap in the same MOS call.

```c
#include <agonvec/plot.h>
#include <agonvec/vdp.h>
#include <string.h>

/* Initialize w over a buffer of capacity + 3 bytes, passing only capacity
 * (at most 65532) to av_plot_init. Pass false for an early flush. */
bool submit(av_vdp *v, av_plot_writer *w, bool end_frame)
{
    size_t n = av_plot_size(w);
    if (end_frame) {
        memcpy(w->next, av_vdp_swap, sizeof av_vdp_swap);
        n += sizeof av_vdp_swap;
    }
    if (n && !av_vdp_send(v, w->data, n)) return false;
    if (end_frame) av_plot_reset(w);
    else av_plot_reuse(w);
    return true;
}
```

`av_plot_reuse` preserves the predicted pen across a pure flush. Invalidate
it after unrelated drawing. The swap can also be sent as a separate span.
No send requests confirmation automatically.

## Completion choices

- **Submission only:** send the frame including swap. No clock or reply
  read on the ordinary send path.
- **Asynchronous GP:** after successful submission call `av_vdp_request(&v)`.
  `true` means `AV_VDP_PENDING`. Prepare the next frame while the previous
  one completes. A second request returns `false` and leaves the first
  pending. The next valid send drains first, even on an early flush.
- **Synchronous GP:** call `av_vdp_request(&v) && av_vdp_drain(&v)`.
  A successful drain of a pending GP changes `status` to `AV_VDP_OK`.
  Draining an idle stream succeeds without I/O and confirms nothing new.
- **Point fence:** `av_vdp_pixel(&v, true)` drains GP, submits a drawing
  flush and a point query at (0,0), then waits for the point flag. Use
  `false` for the query alone. Only the point bit is cleared before
  submission. Flush and query form one 10-byte MOS write (7 bytes
  without flush). Use a fence after setup if readiness matters.

Drain explicitly before external output, pauses, measurement boundaries,
scene changes and exit, including frames with no send. The calls above
keep their low-24-bit deadlines, automatic drains and Boolean results.
Use the measured calls below for exact first-probe classification and
shared timestamps.

## Optional measured fences

Added in **0.1.5**. Existing callers can rebuild without changing their
VDP calls or `av_vdp` storage. Both interfaces are in the same object;
see [build requirements](../BUILD.md) for the U32 runtime helpers.

Use the **same** `av_vdp`. The caller owns an `av_vdp_fence` containing
two `uint32_t` fields, `start` and `end` (8 bytes total on ADL). Pass a
valid fence pointer. Set `start` immediately before the request, using an
existing raw U32 MOS sample or `av_vdp_now()`. Neither measured request
nor measured point query takes another start sample. Keep the original
start until completion. Do not reuse the fence for a second request.

```c
av_vdp_fence f;
f.start = av_vdp_now();
if (!av_vdp_request_measured(&v, &f)) return false;
/* Prepare work without sending anything. At the first output gate: */
uint32_t check = av_vdp_now();
uint8_t result = av_vdp_drain_measured(&v, &f, &check);
if (result != AV_VDP_READY && result != AV_VDP_BLOCKED) return false;
uint32_t wait = f.end - check;
```

`av_vdp_request_measured` checks the same baseline and sends the same
four bytes as `av_vdp_request`. A second request of either kind fails
without disturbing the pending one. **Drain explicitly before any
implicit drain**, including an early send. The transport saves the low
24 bits for compatibility. A legacy drain or send can consume the pending
GP under the legacy deadline, losing the measurement. Only the measured
drain with the original caller-owned anchor checks all 32 bits.

| `av_vdp_drain_measured` result | Meaning |
|---|---|
| `AV_VDP_IDLE` | Nothing pending. No new confirmation, echo read, clock sample or `end` update. |
| `AV_VDP_READY` | Expected echo on the first probe. With a gate, `end` is exactly that gate, with no internal clock sample. |
| `AV_VDP_BLOCKED` | Expected echo on a later probe. `end` is the receipt sample, even when `end - check` is zero. |
| `AV_VDP_ERROR` | Inspect `v.status`. A failed pending drain records the final timestamp used; an already faulted channel leaves `end` untouched. |

These are **result codes**, not Boolean success or transport status.
Only READY and BLOCKED confirm a GP. The transport never peeks at GP
twice to classify the same probe. A synchronous GP uses the same request
followed immediately by `av_vdp_drain_measured(&v, &f, NULL)`: even a
first hit takes one receipt sample. Use `f.end - f.start` for its duration.
For asynchronous submission the caller can separately time the return
from the request. If that sample already reaches the deadline, use it
as the gate immediately. Frame attribution, counters and accounting for
overlapped work belong to the caller.

`av_vdp_pixel_measured(&v, flush, &f)` requires an idle channel. It
returns `false` without writing or consuming a pending GP otherwise.
With `flush`, it submits `23,0,0xCA` in a **separate** MOS call. It then
clears only the point bit, sends `23,0,0x84,0,0,0,0` in one call and
waits for the point bit. Without `flush` it skips the first write.
The single interval includes any flush. A reply supplies `end`; a missing
or late reply returns `false` with `AV_VDP_TIMEOUT` and the last time
used in `end`. Unlike the SDK's unbounded wait, this stops normal output.
The flag is not a sequence number; never overlap point queries.

### U32 clock and deadlines

Use unsigned `end - start` modulo 2³², within one U32 revolution. Do not
use `av_elapsed` or zero-extend `av_mos_now()` for this API. The source is
the [same MOS counter](clock.md), not a higher-resolution timer. On ADL
`av_vdp_now()` timestamps one indivisible low-24-bit load. It reads the
upper byte before that load and refreshes it afterwards only if the low
word is below 65,536. In that window a carry could just have occurred;
outside it the earlier upper byte is valid. This assumes a running or
stopped counter, no resets and less than 65,536 ticks between accesses.
There is no retry or second low-word sample.

The deadline is **120 ticks from `start`**, not from the gate. A gate
already at or past the deadline times out immediately with `end` set to
that gate. A first match at elapsed 119 succeeds even if MOS now reads
120. Otherwise each full batch of 256 misses and each observed change
uses one sample for both expiry and `end`; elapsed 119 is accepted,
120 is too late. Timeout takes precedence over a late mismatch. At the
batch limit the last batch sample is final. Discard failed measurements.

## Failure and mode lifecycle

GP requests the previous echo plus one modulo 256. MOS alone writes
`sysvar_gp`. A changed baseline before request or an unexpected echo
sets `AV_VDP_MISMATCH`. An unchanged echo is still pending. Both waits
expire at **120 raw MOS ticks** from request or after **8,192 × 256**
unsuccessful reads, even with a stalled tick source. The unmeasured calls
sample after each batch and on a change, including the first match;
drain within one 24-bit revolution. A late observation is `AV_VDP_TIMEOUT`.
MOS itself can block on UART/CTS
inside `mos_puts`; the poll budget cannot interrupt that call.

`av_vdp_enter(&v)` submits mode 129, pixel coordinates and cursor off
in one 9-byte block using `av_vdp_send` (automatic drain). Pair it with
one `av_vdp_leave(&v)` on exit. Leave drains and submits mode
0 and cursor on in one 5-byte block, even after a synchronization error. This is best-effort
cleanup, not a restoration of an arbitrary previous mode.

Both errors replace pending state and block further normal output. Leave
returns `false` on such errors and preserves the cause. Stop the run,
discard failed measurements and do not retry or switch rendering paths
mid-frame. Reinitializing the object cannot disambiguate a delayed reply.

### Externally synchronized mode transitions

Available since **0.1.7**. Use this pair when the caller owns completion
and needs a separate binary `mos_puts` per command. The `uint8_t mode`
argument is the raw mode
byte, including any double-buffer flag. Pixel coordinates and cursor off
are part of entry; exit turns the cursor on. The caller owns palette,
GCOL, any later colour changes and pen invalidation.

| Call | MOS blocks in hex (`/` separates writes) | Lengths |
|---|---|---|
| `av_vdp_enter_split(&v, 129)` | `16 81 / 17 00 C0 00 / 17 01 00` | 2 / 4 / 3 |
| `av_vdp_leave_split(&v, 0)` | `16 00 / 17 01 01` | 2 / 3 |

Neither function drains, reads a reply, samples time or requests a fence.
Complete and account for any [measured GP](#optional-measured-fences)
first, with its original fence and gate. While `AV_VDP_PENDING`, both
return `false` without I/O, even if the echo has already arrived. The
request remains available for `av_vdp_drain_measured`.

On `AV_VDP_OK` both calls submit all listed blocks and return `true`.
After `AV_VDP_TIMEOUT` or `AV_VDP_MISMATCH`, entry sends nothing and
returns `false`. The caller must issue **one** split leave for terminal
cleanup. It submits both return blocks and returns `false` to report
the preserved fault. Do not retry, follow it with bundled leave or
resume normal output. A successful submission is not a VDP acknowledgement.
