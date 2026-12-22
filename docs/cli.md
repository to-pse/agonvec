# Command line and decimal fields

Select `cli` and include `<agonvec/cli.h>`. Each game supplies one
NULL-terminated list of option pointers. Only listed options are accepted
and printed. Use unique, nonempty names without `--` or `=`. For example:

```c
static const av_cli_option *const options[] = {
    &av_cli_help, &av_cli_version, &av_cli_aspect, &av_cli_seed, NULL
};
```

| Option | Result |
|---|---|
| `--help` | Stop with `AV_CLI_HELP`. |
| `--version` | Stop with `AV_CLI_VERSION`. |
| `--aspect=4:3` or `--aspect=16:9` | Set `args.config.aspect`; omitted means `AV_ASPECT_UNSET`. |
| `--seed=N` | Decimal 1..65535 in `args.seed`; zero means omitted. |

Parse `argv[1]` onwards in order. Match case and the entire name. A value
must follow `=` in the same argument. The last valid setting wins. The
first error, help or version request stops parsing immediately. No aliases,
positional arguments or silent corrections.

```c
av_cli_args args;
av_cli_status status = av_cli_parse(&args, argc, argv, options, NULL);
if (status == AV_CLI_HELP) {
    av_cli_print_help(options, write_text, output);
} else if (status == AV_CLI_VERSION) {
    av_cli_print_version("Game", GAME_VERSION, NULL, write_text, output);
} else if (status == AV_CLI_OK) {
    /* Select config for this step. Check its result before starting play. */
    result = av_config_resolve(&snapshot, &args.config, profile, reader, env);
} else {
    /* Report status and args.error_index; do not start or read settings. */
}
```

`AV_CLI_UNKNOWN` includes unlisted options. `AV_CLI_MISSING` means a
required value is absent or empty. `AV_CLI_INVALID` includes a value on a
flag. `AV_CLI_BAD_ARGUMENT` indicates invalid API input. `error_index` is
the offending `argv` index or zero when none applies. The parser resets
`args` each call. Only consume parsed state on success. Seed choice when
omitted, RNG state and score eligibility belong to the game or profile.

`write_text(void *output, const char *text)` receives NUL-terminated
fragments with CRLF line endings. Version output includes the game and
agonvec. Pass an optional NULL-terminated string list such as
`{"library 1.2", NULL}` for extra versions supplied by the consumer.

## Extension options

Add pointers to static `av_cli_option` descriptors in the same list. Each
descriptor provides a name, value syntax (`NULL` for a flag), a short help
line and a handler. The handler receives common arguments, the caller's
context and a borrowed value (`NULL` for a flag). Validate the whole value,
assign to caller-owned scratch fields and return `AV_CLI_OK` or
`AV_CLI_INVALID`. Initialize scratch state before parsing; discard it after
an error or early exit. Defer side effects and cross-option checks until
all arguments are known. See [the example](../tests/host/cli.c) for both forms.

With `AGONVEC_CLI_OPTIONAL_VALUES` enabled, use `AV_CLI_OPTIONAL("NAME")`
in the value syntax slot for `--option[=NAME]`. The handler gets `NULL`
for `--option` and a nonempty string for `--option=NAME`. `--option=` is
invalid. The [benchmark module](benchmark.md) enables this feature and
supplies the `--benchmark[=NAME]` and `--benchmark-steps=N` descriptors.

## Decimal fields

`decimal` alone provides `<agonvec/decimal.h>`. For example, to read three
digits starting at `row + 4`, use
`av_decimal_u32(row + 4, 3, 0, UINT32_MAX, &score)`. Pass a readable span,
not the size of a string including its terminator. Only ASCII digits are
accepted. Leading zeros are decimal. Empty spans, signs, whitespace,
separators, embedded NUL, overflow and values outside the inclusive bounds
return `false` without changing the destination. The caller locates the
field, validates delimiters and applies any format-specific width limit.
