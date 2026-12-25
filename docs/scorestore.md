# MOS highscore storage

Select `scorestore` and include
[`<agonvec/scorestore.h>`](../include/agonvec/scorestore.h). This adds
[`scorecodec`](scorecodec.md), [`scores`](scores.md) and `decimal`. Use
the selection's `AGONVEC_CPPFLAGS` for all sources. The store requires
the MOS 3 FatFS calls in agondev 0.23. AGONRUNTIME-ADDON 0.1.5 provides
all eight wrappers, available since 0.1.4. The store has no graphics or
input dependency.

## Example: ten places

```c
#include <agonvec/scorestore.h>

static av_score_entry rows[10];
static av_scores table;
static char work[188];  /* ten places, eight-byte game ID */
static const av_scorestore store = {
    "AGONZONE", "/agonzone.hi", "/agonzone.bak", "/agonzone.tmp",
    work, sizeof work
};

av_scorestore_result load_scores(av_score_format *format)
{
    if (!av_scores_init(&table, rows, 10)) return AV_SCORESTORE_INVALID_TABLE;
    return av_scorestore_load(&store, &table, format);
}

/* Call after a successful insertion, or to retry an unsaved change. */
av_scorestore_result save_scores(void)
{
    return av_scorestore_save(&store, &table);
}
```

Initialize once. On a later reload, call `av_scorestore_load` directly
to preserve the current table if no file can be used. The game decides
whether to continue with an empty table, report a failure or retry.

## Caller contract

`av_scorestore` holds four borrowed, NUL-terminated strings (`game`,
`primary`, `backup`, `temporary`), a writable `buffer` and its byte `size`.
Keep the strings, configuration, initialized table, rows, buffer and optional
outputs alive and separate throughout each call. Buffer contents
are scratch. No state or open handle is kept between calls.

| Exact game ID | Primary (P) | Backup (B) | Temporary (T) |
|---|---|---|---|
| `AGONZONE` | `/agonzone.hi` | `/agonzone.bak` | `/agonzone.tmp` |
| `AGONOIDS` | `/agonoids.his` | `/agonoids.bak` | `/agonoids.tmp` |

Use the [codec ID grammar](scorecodec.md#version-1) and three valid paths
reserved for that game on the same volume. The store rejects empty paths,
identical paths and ASCII case-only differences. The caller must exclude
all other aliases, including short names, relative components and filesystem
normalization. Do not change the current directory, volume or files from
another context during an operation.

Supply at least `30 + game_length + 15 * table.capacity` bytes, even when
empty. `AV_SCORECODEC_BUFFER_SIZE(capacity)` covers any supported ID.
Ten places need 188 bytes for either ID above, or 196 for any ID. At
255 places and 16 ID bytes the bound is 3,871 bytes. Use a real span no
larger than `PTRDIFF_MAX`.

## Loading

`av_scorestore_load(&store, &table, &format)` looks at P, then B, then T.
It stops at the first complete, valid file for the expected game. The
return value identifies the source. `format` receives the original codec
format; pass `NULL` if not needed. No merging, time comparison, cleanup,
migration or rename occurs. Failure preserves the table and format.

A read uses `ffs_fopen(FA_READ)`, one bounded `ffs_fread`, `ffs_feof`,
`ffs_ferror` and `ffs_fclose`. Only `FR_NO_FILE` means missing. A short
read without EOF is an I/O failure; a full buffer without EOF is oversized.
An exact fit with EOF is accepted. Even a close error prevents publication.
Zero bytes are invalid. An old AGONOIDS file ending at a complete row
boundary may already have been truncated; its format cannot detect that.

### Detecting I/O errors during recovery

`av_scorestore_load_ex(&store, &table, &format, &had_io_error)` performs
the same load and returns the same result. The optional `bool` output is
cleared before argument validation. It becomes true if **any attempted
copy** encounters an I/O error, even if a later copy loads successfully.
Passing `NULL` for this output is equivalent to `av_scorestore_load`.
Neither call retries a read or inspects copies after the first success.

An open failure other than `FR_NO_FILE`, a short read without EOF, a
reported count above the requested size, a file error or a failed close
sets the flag. Missing, malformed, incompatible and oversized files alone
do not. In particular, a full buffer without EOF is a size conflict.

For example, an inaccessible P followed by a valid B returns
`AV_SCORESTORE_BACKUP` with `had_io_error == true`. A missing P followed
by the same B returns `AV_SCORESTORE_BACKUP` with `had_io_error == false`.
To protect files after a transient read error, keep the flag in the game
until the next load and skip the save call while it is set. The store does
not retain the flag or change its save policy.

## Saving and recovery

`av_scorestore_save(&store, &table)` returns `AV_SCORESTORE_OK` only after
the verified T has been renamed to P. The RAM table never changes. If a
save fails, the game can keep the new score and retry later.

Each attempt checks the arguments and table, then reads and validates
existing files again, without publishing any rows. An I/O error, a foreign
game, an excessive count or an unreadable excess beyond the buffer stops
the save before any file change. The codec serializes once, always as
`AGONVEC-HIGHSCORES-1`.

| Initial state | Before writing T | After verifying T, before installation |
|---|---|---|
| P valid | P protects the old state | Remove B if present, rename P to B |
| P absent or invalid, B valid | Keep B | Remove invalid P if present; keep B |
| Only T valid | Remove invalid B if present, rename T to B | Remove invalid P if present; keep B |
| No valid copy | No preparation | Remove invalid P if present; leave B alone |

The writer opens T with `FA_WRITE | FA_CREATE_ALWAYS`, checks the exact
write count, file error and close result, then reopens it. It compares
every byte in blocks of up to 32 bytes against the original encoding,
checks EOF at the expected length, file error and close. A mismatch,
short read or extra byte stops rotation. A failed stage can leave T on
disk. If it was the only valid copy, the previous T is already safe in B.

Each removal and rename must succeed before the next dependent step.
FatFS rename does not replace an existing destination. The final step is
T → P. If it fails after moving a valid P to B, the store tries B → P
once, with verified T still in place. Otherwise it leaves any fallback
B alone. No failure cleanup removes T. A subsequent load always uses the
same P, B, T priority; even a complete T alone does not prove a successful
save. A valid fallback can become the regular primary on the next save.

Legacy files migrate only on a regular save. For AGONOIDS, both loading
and pre-save inspection accept [LF, CRLF or mixed line endings](scorecodec.md#legacy-input-and-migration).
A valid historical P becomes B byte for byte on that rotation. Later
saves may replace this backup. Older game versions may not understand
the new primary.

## Results

`av_scorestore_result` is one byte. All names below have the prefix
`AV_SCORESTORE_`.

| Result | Meaning |
|---|---|
| `PRIMARY`, `BACKUP`, `TEMPORARY` | Load succeeded from the indicated file. Earlier choices were unusable. |
| `IO_ERROR` | Read-side error, including an inaccessible path or failed close. Save classification stops here. |
| `INVALID` | No valid file, at least one invalid or incompatible file |
| `MISSING` | All three files absent |
| `BAD_ARGUMENT`, `NO_SPACE`, `INVALID_TABLE` | Invalid arguments or ID, insufficient work span, or invalid table |
| `OK` | Save installed the new primary |
| `CONFLICT` | Save refused a wrong game, excessive count or overlong input |
| `PROTECT_FAILED` | Could not clear B or move the sole valid T to B |
| `WRITE_FAILED`, `VERIFY_FAILED` | Staging write or read-back failed, including open and close |
| `ROTATE_FAILED` | Could not clear B, move P to B or remove invalid P |
| `INSTALL_FAILED` | T → P failed without a newly rotated primary to restore |
| `RESTORED` | Save failed; the old primary was moved back successfully |
| `RESTORE_FAILED` | Both installation and the one restoration attempt failed; check B and T on the next load |

When no load succeeds, `IO_ERROR` takes priority over `INVALID`, then
`MISSING`. A successful fallback takes precedence over all earlier errors.
Save reports the first blocking step, or the restoration outcome after a
failed installation.

## Cost and limits

ADL `-Oz`, agondev 0.23: `scorestore.o` has 1,616 bytes of code, 6 bytes
of constants and no mutable static data. Store inspection adds 227 bytes
to the codec. The eight direct FatFS wrappers total 133 bytes if none
are already linked.
For ten places the table, configuration and 188-byte buffer total 281 bytes,
excluding strings and stack. Verification uses one 36-byte `FIL` and a
32-byte comparison block inside the 85-byte stage frame. The save frame
adds 24 bytes, plus call overhead and MOS stack use.

The shared load frame is 17 bytes. Calling `av_scorestore_load_ex` directly
uses one additional three-byte argument slot compared with the original
three-argument implementation. The optional flag occupies one caller byte.
The compatibility wrapper `av_scorestore_load` adds 18 stack bytes while
the shared load runs (saved IX, four arguments and a return address).

The emulator checks exercise MOS 3.0.2 with HostFS and FAT16 images. The store checks
reported counts, status and visible file contents. A failed close is
reported; the library cannot guarantee what the filesystem retained.
Read-back does not prove physical media durability. Neither a rename nor
the multi-step rotation is assumed atomic across power loss.
