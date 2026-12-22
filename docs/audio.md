# VDP audio

Select `audio` in `AGONVEC_MODULES` and include
[`<agonvec/audio.h>`](../include/agonvec/audio.h). This adds only the
[ordered VDP transport](vdp.md). Apply `AGONVEC_CPPFLAGS` when compiling
`vdp.c` as well. Audio does not enter a graphics mode or use VDP buffers.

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
