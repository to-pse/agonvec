# Numbered CSV export

Select `csv` in either profile. It adds no other AGONVEC modules. Include
`<agonvec/csv.h>` and use AGONRUNTIME-ADDON (tested with 0.1.2 and 0.1.5)
on MOS 3+, ADL, MB=0.
Call `av_csv_save_new` synchronously **after** measurement, once per report.
Skip the call when disabled (`AV_CSV_DISABLED` is for the consumer).
See [the small consumer](../tests/adl/csv25.c) and [build checks](../BUILD.md#csv-checks).

## Input and ownership

- Supply a fixed stem, e.g. `demo-session-v1`, an existing absolute directory
  such as `/` or `/reports`, and a NUL-terminated static header including
  its final LF. Use ASCII letters, digits, `.`, `_` and `-` for names.
  No empty segments, trailing dots or trailing slash except for `/`.
  The complete path is at most 127 bytes plus NUL.
- Supply 1–255 fields and 1–255 rows. Header names are nonempty tokens
  separated by commas. The consumer owns their meaning and order.
  The emitter receives a borrowed context and the one-based row number.
  Emit fields only; return false to stop. Use explicit index and count
  columns in multi-row reports so readers can detect missing rows.
- Keep all inputs immutable and alive through return. Supply disjoint
  writable storage for `path`, `work` and `out`. Only one data row needs
  to fit in `work`. The header and each row are limited to 4095 bytes
  including LF, plus a NUL in memory. `path` retains the chosen name
  when `file_number` is nonzero. Discard `work` after the call.

## Fields

`av_csv_begin` resets a writer and its sticky error. `av_csv_empty`,
`av_csv_token` and `av_csv_uint` insert separators automatically. Tokens
are nonempty C strings from `[A-Za-z0-9._:+/@=;-]`; `max_bytes` excludes
NUL. Use `av_csv_empty` for missing values, including the last field.
Zero is `0`. Unsigned values through 4294967295 use plain decimal.
No quoting, whitespace, blank lines, truncation or replacement characters.
`av_csv_finish` checks the field count, appends LF and NUL, and returns
the transfer length **excluding** NUL. Start each new row with `begin`.
The file writer handles both calls for the emitter.

## Files and failures

The only creation mode is `FA_WRITE | FA_CREATE_NEW`. Each directory and
stem has its own sequence from `-000001.csv` through `-999999.csv`.
Only `FR_NO_FILE` is free. At most 21 probes find the next number for
a contiguous sequence; a gap may be reused after external changes.
The result need not be the first gap or the highest number plus one.
`NUMBER_LIMIT` can occur despite gaps. `COLLISION` means another creation
won the race; there is no retry.

Each header and complete row is sent once. A failed transfer or a count
mismatch stops output. Every successful creation gets one close attempt.
Only `AV_CSV_OK` confirms all writes, close and a final regular-file size
check. This is not a transaction or a guarantee against power loss.
Retain partial files: the next export treats their names as occupied.

`created` records successful creation. `written_bytes` includes reported
partial transfers; `rows_written` counts only confirmed data rows.
`failed_row` is zero outside a data row. The first failure determines the
return status. `fs_code` is meaningful when `fs_valid` is set, including
zero for a short write or a size/type mismatch with `FR_OK`. Close status
is also available independently in `close_code` when `close_attempted`.
