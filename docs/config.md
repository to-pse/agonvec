# Startup configuration

Select `config` and include `<agonvec/config.h>`. Pass parsed values, not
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
