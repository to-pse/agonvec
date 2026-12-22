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
  submission. Use a fence after setup if readiness matters.

Drain explicitly before external output, pauses, measurement boundaries,
scene changes and exit, including frames with no send. To time a pending
GP, bracket the explicit drain with clock samples before the next write.
Charge the residual wait once to the previous frame. Count a confirmation
only on successful transition from pending. The game selects its FPS event.

## Failure and mode lifecycle

GP requests the previous echo plus one modulo 256. MOS alone writes
`sysvar_gp`. A changed baseline before request or an unexpected echo
sets `AV_VDP_MISMATCH`. An unchanged echo is still pending. Both waits
expire at **120 raw MOS ticks** from request or after **8,192 × 256**
unsuccessful reads, even with a stalled tick source. Time is sampled after
each batch and on a change; a late observation is `AV_VDP_TIMEOUT`.
Drain within one 24-bit tick revolution. MOS itself can block on UART/CTS
inside `mos_puts`; the poll budget cannot interrupt that call.

`av_vdp_enter(&v)` submits mode 129, pixel coordinates and cursor off.
Pair it with one `av_vdp_leave(&v)` on exit. Leave drains and submits mode
0 and cursor on, even after a synchronization error. This is best-effort
cleanup, not a restoration of an arbitrary previous mode.

Both errors replace pending state and block further normal output. Leave
returns `false` on such errors and preserves the cause. Stop the run,
discard failed measurements and do not retry or switch rendering paths
mid-frame. Reinitializing the object cannot disambiguate a delayed reply.
