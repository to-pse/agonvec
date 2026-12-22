# Highscore tables

Select `scores` and include [`<agonvec/scores.h>`](../include/agonvec/scores.h).
The game decides which runs may submit scores. The table decides whether a
score ranks among the highest values that fit.

## Example: ten places

```c
#include <agonvec/scores.h>

bool example(void)
{
    av_score_entry rows[10];
    av_scores table;
    if (!av_scores_init(&table, rows, 10)) return false;
    if (av_scores_insert(&table, 1000, "AAA") < 0) return false;

    uint32_t score = 1000;
    if (av_scores_rank(&table, score) < 0) return false;
    /* The game can request initials here. Use the actual rank below. */
    int rank = av_scores_insert(&table, score, " B ");
    if (rank < 0) return false;
    const av_score_entry *row = av_scores_at(&table, rank);
    return table.count == 2 && rank == 1 && row &&
           row->score == score && row->initials[1] == 'B';
}
```

## Ownership and access

`av_scores_init(&table, storage, capacity)` requires a non-null table and
a separate, writable array of at least `capacity` entries. Capacity is
checked as `size_t` before narrowing and must be 1…`AV_SCORES_MAX_CAPACITY`
(255). Failure returns `false` without changing the table. Success sets
`table.entries`, `table.capacity` and `table.count = 0`. Initialization
and reinitialization leave the array bytes alone.

Keep the storage alive while using the table. Use separate arrays for
independent tables. Treat the fields as read-only and use only initialized,
valid tables for ranking, insertion and access. Only the first `table.count`
entries are occupied; there are no placeholder scores.

`av_scores_at(&table, index)` returns a borrowed `const av_score_entry *`
or `NULL` for any index outside the occupied prefix. Indices start at zero;
add one for the displayed place. Reacquire borrowed pointers after successful
insertion or reinitialization: the row at that address may have changed.
For sequential access, iterate over the occupied prefix in order.

## Ranking and insertion

`av_scores_rank(&table, score)` is read-only. It finds the first strictly
lower score, or the end of the occupied prefix. A new tie goes **after**
all existing ties. Every positive `uint32_t` up to `UINT32_MAX` qualifies
when space remains. In a full table the score must beat the last entry.

`av_scores_insert(&table, score, initials)` ranks once against the current
table, even if an earlier query succeeded. It checks the score before the
initials. It shifts only the affected rows, dropping the old last row if
full. The three input bytes may come from a current row. A rejected call
preserves the count and storage.

| Result (`int`) | Meaning |
|---|---|
| 0…254 | Predicted index for `rank`, actual inserted index for `insert` |
| `AV_SCORES_ZERO` | Zero is not a valid score |
| `AV_SCORES_NO_RANK` | Positive score too low or tied with the last row of a full table |
| `AV_SCORES_BAD_INITIALS` | Qualifying score, but missing or invalid initials (`insert` only) |

Test for a **negative** result before using an index. Zero is first place.

## Initials and validation

An entry has a `uint32_t score` and `char initials[3]`. Initials are three
bytes, **not a NUL-terminated string**. `av_scores_initial(c)` accepts
ASCII `A`–`Z`, `0`–`9`, space and `.-!?*&`. `av_scores_initials(bytes)`
checks the three bytes as supplied. A null pointer fails; otherwise supply
at least three readable bytes. No fourth byte is read. All spaces, including
three spaces, are valid and preserved. NUL, lowercase and non-ASCII bytes
are invalid. There is no case conversion, trimming or replacement.

`av_scores_valid(&table)` checks the table and storage pointers, nonzero
capacity, count, initials, positive scores and non-increasing order. It
accepts an initialized empty table and equal neighbors. It neither sorts nor
repairs. The caller still guarantees the array length and lifetime.

## Cost

The table uses `sizeof(av_scores) + capacity * sizeof(av_score_entry)`
bytes. With agondev 0.23 ADL, that is 5 B plus 7 B per place, **75 B for
ten**. On the tested 64-bit Linux host the sizes are 16 B and 8 B, or 96 B
for ten. The native layout is not a file format. At `-Oz` the module has
624 B of code and no static data. The inline accessor adds caller code.
Ranking and insertion are linear in the occupied count. Insertion needs
only a three-byte initials copy and scalar state, not a second table.
