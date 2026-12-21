# Startup configuration

Select `config` and include `<agonvec/config.h>`. Pass [parsed values](cli.md), not
command lines. Zero-initialize `av_config_cli`: zero in each input slot
means **omitted**. Reject malformed CLI tokens at parsing time; never map
them to zero. The resolver rejects out-of-range values and conflicting
profile locks before reading or writing anything.

```c
av_config_cli cli = {.aspect = AV_ASPECT_4_3};  /* explicit default */
av_config snapshot;
av_config_result result = av_config_resolve(&snapshot, &cli, NULL, reader, ctx);
```

On `AV_CONFIG_OK`, use `snapshot.aspect.value` for layout. Each field has
`origin.source` and `origin.status`. Only aspect is an effective setting;
never hash the entire snapshot. The other fields are independent reports.

| Field | Environment name | Exact text | Default |
|---|---|---|---|
| `aspect` | `AgonVec$Aspect` | `4:3`, `16:9` | `4:3` |
| `platform` | `AgonVec$Platform` | `hardware`, `emulator` | unknown |
| `emulator` | `AgonVec$Emulator` | `fab` | unknown |
| `host_os` | `AgonVec$HostOS` | `linux`, `windows` | unknown |
| `host_arch` | `AgonVec$HostArch` | `aarch64`, `x86_64` | unknown |

With a null profile, CLI overrides environment, then defaults apply.
A non-null `av_config_profile` skips the aspect read: a locked value wins
even over an identical CLI value; an unlocked profile uses CLI or default.
Metadata follows normal precedence in both modes.

`av_env_read` in `<agonvec/env.h>` accepts any name and a byte capacity
including the terminator. Return `AV_ENV_OK` only for complete nonempty
strings. The current token sets need nine bytes including NUL. No reader
means `AV_ENV_UNSUPPORTED`. Unrecognized text becomes `AV_ENV_INVALID`;
any failed read uses the field default. Bypassed reads are `AV_ENV_SKIPPED`.
Each resolution reads each needed field once and retains no pointers.

## MOS reader

Select `mos_env` for MOS 3.0+ in ADL mode with MB=0. Include
`<agonvec/mos_env.h>` and pass `av_mos_env_read, NULL` as the last two
arguments of `av_config_resolve`. The reader is also usable on its own:

```c
char text[32];
av_env_status status = av_mos_env_read(NULL, "Example$Label", text, sizeof text);
```

Use separate name and destination buffers. Supply a nonempty literal name
without spaces, control characters, `*` or `#`. Capacity must fit a positive
MOS `int`. On failure the first byte is cleared if writable; only use text
on `AV_ENV_OK`. The reader accepts raw strings only. It rejects foreign
matches, numbers, macros and code variables. MOS itself can invoke a code
variable's getter before its type is known, even on a raw read.

Test on a disposable MOS 3 SD directory:

```text
SET AgonVec$Aspect 16:9
SET AgonVec$Platform emulator
RUNBIN env04.bin
RUNBIN env04.bin --aspect 4:3
RUNBIN env04.bin ref
```

Expect `Aspect=16:9 ENV/OK`, then `Aspect=4:3 CLI/SKIPPED` and
`Aspect=4:3 PROFILE/SKIPPED`. The `Platform=emulator ENV/OK` line should
remain in all three runs. These are `env04` test switches only. The shared
CLI uses `--aspect=4:3` with an equals sign.
