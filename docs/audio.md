# VDP audio

Choose one owner for the audio reply stream. Both use the same channel
plan, configuration checks and packet encoders, and add only the
[ordered VDP transport](vdp.md). Apply `AGONVEC_CPPFLAGS` to all sources.
Audio does not enter a graphics mode or use VDP buffers.

| `AGONVEC_MODULES` | Header | Scheduling |
|---|---|---|
| `audio` | [`<agonvec/audio.h>`](../include/agonvec/audio.h) | Automatic setup and release GP, early flush on overflow |
| `audio_external` | [`<agonvec/audio_external.h>`](../include/agonvec/audio_external.h) | [Caller-controlled](#external-synchronization) fences and submission |
| `audio_diagnostics` | Same as external | Development only; includes `audio_external` and enables checked probes |

The following example and `av_audio_*` calls describe the automatic API.
Its setup still drains a pending GP, waits up to 120 ticks from before
submission and requires reply 1. Complete measured fences explicitly
before using any automatic I/O.

## Channel plan

Reserve distinct physical channels in 0…31 for one audio owner. The VDP
acknowledges ENABLE even for an already enabled channel. It cannot identify
another owner. Coordinate the plan with all other audio users **before**
initialization; setup silences and reconfigures the assigned channels.
Live calls address **slots** in this array, not the physical numbers.

```c
#include <agonvec/audio.h>

/* The transport is already initialized. These play on channels 4 and 7. */
typedef struct {
    av_audio audio;
    av_audio_voice voices[2];
    uint8_t wire[32];
} sounds;

bool start_sounds(sounds *s, av_vdp *v)
{
    /* Supply a zero-initialized sounds object. */
    s->voices[0] = (av_audio_voice){.channel = 4, .wave = AV_AUDIO_TRIANGLE};
    s->voices[1] = (av_audio_voice){.channel = 7, .wave = AV_AUDIO_NOISE};
    static const uint8_t envelope[] = {AV_AUDIO_ADSR(7, 2, 70, 25, 80)};
    return av_audio_init(&s->audio, v, s->voices, 2, s->wire, sizeof s->wire) &&
           av_audio_config(&s->audio, envelope, sizeof envelope);
}

bool begin_motion(sounds *s)
{
    return av_audio_play(&s->audio, 0, 20, 110, AV_AUDIO_FOREVER) &&
           av_audio_play(&s->audio, 1, 28, 0, 100) &&
           av_audio_flush(&s->audio);
}

bool change_motion(sounds *s, unsigned hz, unsigned volume)
{
    return av_audio_frequency(&s->audio, 0, hz) &&
           av_audio_volume(&s->audio, 0, volume) &&
           av_audio_flush(&s->audio);
}
```

Check `av_audio_release(&s->audio)` on exit, **including after failed
setup**. Keep the transport, voice array and separate writable wire span
alive until then. Do not copy the live owner or edit its voices. ADL
storage is 17 B per owner, 5 B per voice and a caller-selected span of
15…65,535 B. There is no timer, heap allocation or periodic service.

## Live commands

- `av_audio_play(a, slot, volume, frequency, ms)` starts a note. Levels
  are 1…127. Use 1…65,534 ms or `AV_AUDIO_FOREVER`. The VDP runs the
  duration and envelopes. A new play on a previously started slot first
  sends IDLE: PLAY alone can be rejected while busy. Even identical play
  events retrigger. The owner never guesses expiry from the frame rate.
- `av_audio_frequency(a, slot, value)` changes pitch without replaying.
  The 16-bit value is Hz for square, triangle, saw and sine. Simple
  noise ignores pitch (use 0); VIC noise uses a counter rather than Hz.
- `av_audio_volume(a, slot, value)` changes a continuous sound. Zero stops
  any sound. A positive change on a timed note returns `false`: after
  expiry a VDP volume write could start an unintended indefinite note.
  Frequency and volume updates on stopped slots or with unchanged values
  are successful no-ops.
- `av_audio_wave(a, slot, wave)` accepts `AV_AUDIO_SQUARE`, `AV_AUDIO_TRIANGLE`,
  `AV_AUDIO_SAW`, `AV_AUDIO_SINE`, `AV_AUDIO_NOISE` and `AV_AUDIO_VIC_NOISE`.
  Changing the waveform stops the slot and replaces its generator; start
  it again explicitly. Generator-local rate and duty settings belong to
  the old generator. The voice array retains the latest wave selection.
- `av_audio_stop(a, slot)` queues an immediate IDLE. `av_audio_stop_all(a)`
  queues stops for all started slots and flushes. `av_audio_mute(a, true)`
  does the same and suppresses further PLAY events. `false` unmutes
  without resuming anything. No global volume or unassigned channel changes.

`av_audio_flush(a)` submits the queued bytes in order. Call it when
events are due, including simulation steps with no rendering, and before
other output that must follow them. Appending can flush a full span early.
One stop/play group always fits. A failed operation does not roll back
earlier groups. A nonempty send drains any pending graphics GP first;
building commands and flushing an empty span do not wait. There is no
per-event acknowledgement or wait for silence. Success indicates queued
or submitted commands, not measured playback. Game state decides timing,
priorities, fades and which events to generate during catch-up.

## Checked setup and failure

Initialization fences earlier replies with one GP, reusing an existing
request if pending. It checks ENABLE, IDLE, both envelope removals and
the initial waveform for each channel. Only a confirmed ENABLE adds that
slot to `owned`. MOS retains just the latest audio reply. Set up optional
effects before issuing live commands, while `status == AV_AUDIO_SETUP`.

`av_audio_config(a, packet, length)` accepts one complete, prepacked
command for a physical channel in the plan. It checks structure before
sending the original span. `AV_AUDIO_HEADER(channel, op)` supplies
`23,0,0x85,channel,op`. Use `AV_AUDIO_LE(constant)` for little-endian
words. The supported bodies match the games:

| Op | Body following the header |
|---|---|
| 6 | `1`, attack ms (word), decay ms (word), sustain (0…127), release ms (word); `AV_AUDIO_ADSR` includes the header |
| 6 | `2`, nonzero count, that many (level 0…127, duration word) pairs, `0,0` for empty sustain and release |
| 7 | `1`, nonzero count, repeat (0 or 1), step ms (word, 1…255), then pairs of signed adjustment word and nonzero step count word |
| 13 | Nonzero channel-local generator rate (word) |
| 14 | `0`, square-wave duty byte |

Invalid arguments return `false` before submission. A negative VDP
setup reply sets `AV_AUDIO_REJECTED`; release the confirmed prefix.
A missing reply, wrong channel or failed GP blocks normal transmission.
On a transport error release attempts only emergency IDLE on confirmed
channels and returns `false`. It never replays the failed block.
Normal release discards unsent events, idles each confirmed channel,
removes the envelopes, attaches the default square generator and confirms
the batch with GP. Console-8 VDP command 9 idles a channel; it does not
reconstruct its previous settings or guarantee deallocation by firmware.

## External synchronization

Available since **0.1.8** with `audio_external`. Use one zero-initialized
`av_audio_external` and the **same** `av_vdp`
as graphics. Reserve separate, writable voice and wire spans as above.
Do not pass the embedded `state` to automatic audio functions. Inspect
`state.status`, `state.owned`, `state.used`, `setup_bytes` and `reply`;
leave all state changes to the owner. ADL storage is 22 B plus 5 B per
voice and one caller buffer of `max(15, 5 * count)`…65,535 B. This lets
release always fit every confirmed IDLE. No second wire copy is needed.

```c
#include <agonvec/audio_external.h>

/* The caller owns x, the two planned voices and the 144-byte span. */
bool start_pair(av_audio_external *x, av_vdp *v, av_audio_voice voices[2],
                uint8_t wire[144])
{
    return av_audio_external_init(x, v, voices, 2, wire, 144);
}

bool queue_pair(av_audio_external *x)
{
    return av_audio_external_play(x, 0, 12, 26, AV_AUDIO_FOREVER) &&
           av_audio_external_play(x, 1, 10, 31, AV_AUDIO_FOREVER);
}
```

Start with an idle transport **and no outstanding audio replies**.
The caller establishes ordering, for example at a known quiet startup
or after an already scheduled, confirmed GP covering earlier traffic.
`AV_VDP_OK` alone does not establish this. There is no implicit GP,
drain, drawing flush, pixel query or frame timestamp. Every external
I/O operation rejects `AV_VDP_PENDING` before touching flags, ownership
or the queue. Memory-only appends may overlap a pending GP. Keep the
original [measured fence](vdp.md#optional-measured-fences), gate and
frame accounting; complete it with `av_vdp_drain_measured` before I/O.

### Setup and replies

`av_audio_external_init` validates the whole plan before binding it.
Each slot gets separate ENABLE, IDLE, volume-envelope removal,
frequency-envelope removal and wave requests (5/5/6/6/6 B). Only
a matched ENABLE with reply 1 increments `state.owned`. Before the
first live command, `av_audio_external_config` takes one complete
[checked configuration packet](#checked-setup-and-failure) per call.
`setup_bytes` counts all submitted init and config bytes including the
failing packet. Invalid spans, counter overflow and transport refusal
do not count. A local validation failure leaves the owner unchanged.

Each checked operation clears just the corresponding reply flag,
writes one block, then samples `av_vdp_now()` once. It checks up to
8,192 groups of 256 flag reads. Only a wholly unsuccessful group
samples time again; unsigned U32 elapsed time ≥60 ticks ends the wait.
An observed reply incurs no end sample. The limit cannot interrupt a
blocking MOS write. On a matching channel `reply` holds the raw byte.
Setup requires 1; any other matched value sets `AV_AUDIO_REJECTED`.
`AV_AUDIO_TIMEOUT` and `AV_AUDIO_MISMATCH` in **audio** `state.status`
indicate no usable reply. Ignore the previous `reply` in those cases.
Release the confirmed prefix on failure. There is no retry.

MOS stores only the latest audio reply, without a request sequence.
A late response can still overwrite the audio fields and raise the
flag. Clearing it before another request cannot distinguish a late
same-channel reply. A failed owner stops accepting requests, including
after release. Keep audio off for the session. A new owner requires
independently established quiescence; never reset transport status
to obtain it. After unchecked live output use a [barrier](#development-probes)
before checked probes. After a timed-out cursor query also avoid reusing
the cursor reply slot until earlier replies have been accounted for.

An isolated setup failure does not latch a graphics fault. Other VDP
operations using independent replies (e.g. GP or point) can continue
if the shared transport is healthy, command framing and ordered
delivery are intact, and no outstanding reply can be mistaken for
the next operation's result. Stop normal output if synchronization
is uncertain or the transport itself has failed.

### Explicit queue and release

All names below have the `av_audio_external_` prefix. Live commands
use slot indices and the automatic API's note and level ranges.

- `play` queues exactly one bare PLAY (10 B). The caller must know
  the channel can start; unchecked output does not detect busy refusal.
  `retrigger` always reserves 15 B for IDLE + PLAY, even on first use
  or immediately after a stop.
- `idle` always appends 5 B. `idle_all` appends one IDLE for every
  confirmed slot in ascending **physical channel** order regardless
  of cache. Start with an empty queue for a standalone block.
- `frequency` and `volume` use the same cache and no-op rules as
  automatic updates. Cache entries reflect queued commands, not expiry.
  No append performs I/O. Insufficient space returns false without
  changing the queue or voices; earlier successful groups remain queued.
- Call `send` exactly at the desired output boundary. It submits the
  occupied span once and empties it, or does nothing if empty. A refused
  send retains the queue. There is no per-event wait or time sample.
- `release` rejects pending, otherwise discards unsent events and
  writes all confirmed IDLEs in one ascending block. Separate descending
  18-byte blocks reset commands 6, 7 and 4 with argument zero. There
  is no reply check or GP. With `AV_VDP_TIMEOUT` or `AV_VDP_MISMATCH`
  the same cleanup writes are attempted once; release returns false
  and preserves the fault. Repeated release is a successful no-op.
  No normal restart is possible on that transport. A healthy release
  returns true even after a local setup error; inspect setup separately.

### Development probes

Select `audio_diagnostics` (available since **0.1.8**) with
`CONFIG=development`. Use an empty queue.
After unchecked sends a barrier is required before any query.
`av_audio_external_barrier(x)` writes `23,0,0x82` and waits for the cursor
flag using the same post-write deadline, without consuming an audio reply
as a barrier.
Require exclusive use of the cursor response and ordered VDP processing.

Since **0.1.9**, `av_audio_external_ack_gp(x, vdp, drain_result)` can
acknowledge a measured frame GP that already covers a running-channel
check. Keep the cursor barrier for stop and busy checks.

- **Caller:** Pass the actual `av_vdp_drain_measured` result for a GP
  successfully requested **after** the last audio write on this same
  ordered transport. Complete and account for that frame with its original
  fence and gate before acknowledging. No audio write may intervene.
  Discard an old result on any later audio output. Ensure all earlier
  replies are accounted for and no late or competing reply can be mistaken
  for the next one. If ordering or reply ownership is uncertain, do not
  acknowledge or query.
- **Library:** Checks a healthy, initialized owner, empty queue, identity
  of the bound transport, `AV_VDP_OK` (no pending GP or fault), and a
  supplied result of `AV_VDP_READY` or `AV_VDP_BLOCKED`. Neither status
  nor the result byte proves which frame was confirmed, whether it covers
  the last send or whether the reply stream is synchronized.

Success clears only `needs_barrier`; the next nonempty send sets it again.
Failure returns `false` without changing state. Neither path writes to MOS,
touches reply flags, samples time, requests a GP or drains one.

`av_audio_external_query_status(x, slot)`, `av_audio_external_query_idle(x, slot)`
and `av_audio_external_query_play(x, slot, volume, frequency, ms)` each
send one checked packet. `true` means **a matching reply arrived**.
Read `x->reply` immediately; zero is a valid result. Only accepted
IDLE/PLAY (1) update the voice cache. A busy test can issue
IDLE / PLAY / PLAY / IDLE / PLAY for replies 1 / 1 / 0 / 1 / 1.
To check stopped channels, send `idle_all`, complete the barrier, then
query each planned slot and test `(x->reply & 7) == 0`; envelope bits
may remain set. On query failure ignore `reply` and inspect both statuses.

## Interactive check

Build `make audiotest`, copy `build/adl/release/audiotest.bin` to the SD
directory and enter `RUNBIN audiotest.bin` in graphical Fab. Reserve
channels **4…8**. The test stays in the current text mode.

| Key | Action |
|---|---|
| `1`…`4` | Short square, triangle, saw or sine on 4 |
| `C` | Start or stop the continuous triangle on 5 |
| `F` / `V` | Cycle its frequency / volume; when off, select the next starting values |
| `5` / `6` | Simple noise / VIC noise on 6 |
| `7` | Frequency sweep with ADSR on 7 |
| `8` | Double pulse with a volume envelope and custom square duty on 8 |
| `9` | Trigger 4, 7 and 8 together; try this with 5 running |
| `S` / `M` | Stop all / toggle mute; while muted use `M` or Esc |
| Esc | Release the channels and return to MOS |

The CLI Fake VDP cannot play this test. `audio22.bin` uses test-only
audio replies and real MOS GP requests for automated checks.
