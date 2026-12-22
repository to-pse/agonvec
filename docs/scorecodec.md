# Highscore file formats

Select `scorecodec` and include
[`<agonvec/scorecodec.h>`](../include/agonvec/scorecodec.h). This selects
[`scores`](scores.md) and `decimal` in either build profile. The codec
operates on complete byte spans. The caller owns all buffers and decides
when to load and save.

## Example: import and encode in memory

```c
#include <agonvec/scorecodec.h>

bool example(void)
{
    static const char old[] = "AGONZONE-HIGHSCORES-1\n A ,1000\nEND\n";
    av_score_entry rows[10];
    av_scores table;
    av_score_format source;
    if (!av_scores_init(&table, rows, 10)) return false;
    if (av_scorecodec_decode(&table, "AGONZONE", old, sizeof old - 1, &source)
        != AV_SCORECODEC_OK) return false;

    /* At the next regular save, regardless of the source format: */
    char output[AV_SCORECODEC_BUFFER_SIZE(10)];
    size_t written;
    if (av_scorecodec_encode(&table, "AGONZONE", output, sizeof output, &written)
        != AV_SCORECODEC_OK) return false;
    /* Only output[0..written) belongs to the file. */
    return source == AV_SCORE_FORMAT_AGONZONE && written == 45;
}
```

## Version 1

```text
AGONVEC-HIGHSCORES-1
AGONZONE
3
AAA,15000
BBB,12000
CCC,8500
END
```

ASCII only. `LF` is one byte (`0x0a`), including after `END`. Quoted
literals are exact and case sensitive. Braces below specify repetition.

```text
file     = "AGONVEC-HIGHSCORES-1" LF game LF count LF row{count} "END" LF EOF
game     = [A-Z0-9_-]{1,16}
count    = [0-9]{1,3}
row      = initial{3} "," score LF
initial  = one byte from "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-!?*&"
score    = [0-9]{1,10}
```

`count` is 0…255 and must fit the destination. A count of zero is followed
immediately by `END` on the next line. Capacity is never stored. Scores
are 1…4294967295 in non-increasing order. Ties keep their file order.
The reader accepts leading zeroes within the field widths. The writer emits
the shortest decimal representation, including `0` for an empty table.
There are no signs, extra spaces around numbers, comments, blank lines,
CR bytes, NUL bytes or trailing data. Spaces in initials, including three
spaces, are significant. Initials are three bytes, never a C string.

The caller supplies a NUL-terminated game ID such as `AGONZONE` or `AGONOIDS`.
The ID in the file must match it exactly. Other IDs following the grammar
need no registration. An unknown header or version is never guessed.
Validation is structural: a changed digit that still yields a valid table
can go undetected. There is no checksum.

## Legacy input and migration

| Detected format | Exact grammar | Required game |
|---|---|---|
| `AV_SCORE_FORMAT_AGONZONE` | `"AGONZONE-HIGHSCORES-1" LF row{0,10} "END" LF EOF` | `AGONZONE` |
| `AV_SCORE_FORMAT_AGONOIDS` | `"AGONOIDS-HIGHSCORES-1" EOL oids_row{0,10} EOF` | `AGONOIDS` |
| `AV_SCORE_FORMAT_AGONVEC` | `file` above | Stored ID |

For **legacy AGONOIDS only**, `EOL` is LF (`0A`) or CRLF (`0D 0A`),
and `oids_row` is `initial{3} "," score EOL`. Each line, including the
header and last row, chooses its ending independently. Mixed files are
valid. A lone CR, a CR inside a field or a missing final LF is invalid.
The same rules apply when the store checks a copy before rotation.
Legacy AGONZONE and version 1 (including game ID `AGONOIDS`) remain LF-only.

Both legacy formats allow empty tables. The AGONOIDS header with its
line ending is sufficient. A cut just after it or any full AGONOIDS row is
indistinguishable from a shorter valid file. An incomplete final row fails.
The codec accepts the widths produced by the old writers; it does not
reproduce the old AGONOIDS `strtoul` reader's tolerance for longer fields.

Decoding does not rewrite files. Migrate on the next regular save by
encoding as AGONVEC version 1. Older game versions may not read that file.
Paths, backups and recovery are outside the codec.

## API and errors

Use separate, non-overlapping storage for the table, its rows, game ID,
byte span and output parameters. Supply actual spans of at most
`PTRDIFF_MAX` bytes. No file span needs a trailing NUL.

- `av_scorecodec_decode(&table, game, data, length, &format)` requires an
  initialized table. Pass `NULL` for `format` if not needed. Keep the input
  unchanged for the whole call. The reader validates the header and all
  rows before replaying rows into the table. Failure preserves the entire
  table, storage and format output. Success replaces the occupied prefix
  and count; reacquire any borrowed row pointers.
- `av_scorecodec_encode(&table, game, data, capacity, &written)` checks
  the ID and `av_scores_valid` before writing. Success returns the exact
  length, with no terminator. An exact fit works. On failure `*written`
  is zero if supplied; discard the output, which may contain a partial
  file. The writer never changes the table.

Both return `av_scorecodec_result`:

| Code (prefix `AV_SCORECODEC_`) | Meaning |
|---|---|
| `OK` | Complete success |
| `BAD_ARGUMENT` | Required pointer missing, invalid caller ID or span too large |
| `UNKNOWN_FORMAT` | No complete supported first line |
| `WRONG_GAME` | Valid but different game ID, explicit or implied |
| `INVALID_DATA` | Malformed content, count mismatch, bad value, order or termination |
| `TOO_MANY` | Declared count exceeds capacity, or too many legacy rows |
| `INVALID_TABLE` | Invalid table metadata, or invalid rows on encode |
| `NO_SPACE` | Output span too small |

## Sizing

For version 1 with `g` game bytes, `n` rows and `d` count digits, the maximum size is
`21 + (g + 1) + (d + 1) + 15*n + 4` bytes. For output, use the number
of decimal digits in `n`; for input, allow three. A row is 6…15 bytes.

| Places | Writer, 8-byte ID | Reader, 8-byte ID | Writer, 16-byte ID | Reader, 16-byte ID |
|---:|---:|---:|---:|---:|
| 1 | 51 | 53 | 59 | 61 |
| 10 | 187 | 188 | 195 | 196 |
| 255 | 3863 | 3863 | 3871 | 3871 |

`AV_SCORECODEC_BUFFER_SIZE(capacity)` gives the last column for any
capacity 1…255. This also covers both legacy formats at ten places:
176 bytes for AGONZONE, 172 for AGONOIDS with LF or 183 with CRLF
(23-byte header and ten 16-byte rows). Both fit the 188-byte buffer for
an eight-byte ID and ten places. The caller must pass the
complete file, checking separately for excess bytes. A buffer can be reused
between calls.

On agondev 0.23 ADL `-Oz`, the codec uses 2,038 bytes of code (2,265 with
store inspection), 72 bytes of constants and no mutable static data.
A ten-place table needs 75 bytes. There is no second table or file copy.
Local frames are 46 bytes for the reader and 12 for encode, plus callees
and call overhead. The writer reverses digits within the output span.
