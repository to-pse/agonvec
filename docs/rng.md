# Reproducible game randomness

Select `rng16` for the one-word Xorshift16 transition or `rng` for the
two-word generator with seeding and bounded draws. The modules can be
selected separately or together. Neither pulls in the other.

## One word: `rng16`

Available since **0.1.10**. Select `AGONVEC_MODULES := rng16` and include
[`<agonvec/rng16.h>`](../include/agonvec/rng16.h).

```c
uint16_t av_rng16_next(uint16_t *state);
```

Pass a pointer to one initialized, writable `uint16_t`. Each call advances
it **once** and returns the entire new word. The three updates are
`x ^= x << 7`, `x ^= x >> 9`, `x ^= x << 8`, in order, truncating to
16 bits after each update. There is no seed adjustment or warm-up.
Zero stays zero. Initial state `42` gives `0x3520`, `0xd772`, `0x2b45`;
`0xc807` gives `0x29e2` on the first call.

This matches the AGONZONE Z15b transition. The caller derives seeds, keeps
separate words for separate streams, and chooses bytes, masks and range
mappings. For example, `av_rng16_next(&ai) >> 8` takes the high byte;
`av_rng16_next(&effects)` advances only `effects` and returns all 16 bits.

The manifest selects `src/rng16_adl.asm` on ADL. For a host build,
substitute `AGONVEC_rng16_HOST_SOURCES` (`src/rng16.c`), the portable C
reference. There are no module or runtime dependencies, allocations or
additional state.

## Two words: `rng`

Select `rng` and include [`<agonvec/rng.h>`](../include/agonvec/rng.h).
Each `av_rng` is a four-byte stream owned by the caller. The module has
no other state, module dependencies, allocation or device calls.

```c
#include <agonvec/rng.h>

typedef struct {
    av_rng spawn, effects;
} game_random;

void start_game(game_random *r, uint16_t seed)
{
    av_rng_seed(&r->spawn, seed);
    av_rng_seed(&r->effects, seed ^ 0xa53c);
}

uint16_t spawn_angle(game_random *r)
{
    return av_rng_bounded(&r->spawn, 360);  /* 0 to 359 degrees */
}

uint8_t particle_direction(game_random *r)
{
    return av_rng_next(&r->effects) >> 8;   /* 256 directions */
}
```

`av_rng_seed` accepts every 16-bit seed, including zero. Seed each stream
before use. The all-zero **state** would stay zero. Replay requires the
same seed and draw order in each stream. Copying a seeded instance copies
its current position. Separate instances let effects consume draws without
moving the spawn stream. Different seeds select different positions on
the same cycle; they do not guarantee disjoint subsequences.

`av_rng_next` advances once and returns 0…65,535. For example, seed 42
starts with `0xd10c`, `0x1e3b`, `0x5228`. For a binary decision use the
high bit or `av_rng_bounded(rng, 2)`. The lowest bit of the sum is still
linear; avoid relying on runs of low bits for successive decisions.

### Bounded draws

`av_rng_bounded(rng, n)` consumes exactly one draw `u`. For `n` from 1
to 65,535 it returns `floor(u * n / 65536)` in `[0, n)`. A zero limit
also consumes one draw and returns zero. There is no division or retry.
ADL uses two byte multiplies for limits below 256 and four otherwise.

For equally likely input words, each bucket gets either `floor(65536/n)`
or `ceil(65536/n)` inputs. Powers of two split evenly. At 360, 16 angles
get 183 inputs each and 344 get 182. The absolute probability error per
bucket is below 1/65,536, but the relative difference can be large for
wide ranges: at 32,769 some buckets get twice as many inputs as others.
Use this mapping for game choices where that trade-off is acceptable.

### Sequence and provenance

The transition is a two-word xorshift with sum output. Start from
`(x, y) = (seed, 0x9e37)` and discard seven draws to spread adjacent seeds.
In 16-bit arithmetic, form `t = x ^ (x << 8)` and
`z = y ^ (y >> 9) ^ t ^ (t >> 3)`. Store `(y, z)` and return `y + z`
modulo 65,536. The state period is 4,294,967,295. Over a full cycle
each nonzero output occurs 65,536 times and zero occurs 65,535 times.

The design follows George Marsaglia's
[Xorshift RNGs](https://doi.org/10.18637/jss.v008.i14) and Sebastiano
Vigna's [sum-output construction](https://arxiv.org/abs/1404.0390).
The 16-bit parameters, seed expansion, C reference and eZ80 implementation
were developed for agonvec. No third-party source was copied. The code
is licensed under GPL-3.0-or-later.

The `rng` sequence is different from `rng16`, even for the same seed.
