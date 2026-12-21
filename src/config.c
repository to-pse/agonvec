/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <agonvec/config.h>

typedef struct {
    const char *token;
    unsigned value;
} option;

static const option aspects[] = {
    {"4:3", AV_ASPECT_4_3}, {"16:9", AV_ASPECT_16_9}, {NULL, 0}
};
static const option platforms[] = {
    {"hardware", AV_PLATFORM_HARDWARE}, {"emulator", AV_PLATFORM_EMULATOR}, {NULL, 0}
};
static const option emulators[] = {{"fab", AV_EMULATOR_FAB}, {NULL, 0}};
static const option systems[] = {
    {"linux", AV_OS_LINUX}, {"windows", AV_OS_WINDOWS}, {NULL, 0}
};
static const option architectures[] = {
    {"aarch64", AV_ARCH_AARCH64}, {"x86_64", AV_ARCH_X86_64}, {NULL, 0}
};

static int valid(unsigned value, const option *choices)
{
    if (!value) return 1;
    for (; choices->token; ++choices)
        if (value == choices->value) return 1;
    return 0;
}

static unsigned resolve(av_origin *origin, unsigned cli, unsigned fallback,
                        const option *choices, const char *name, av_env_read read, void *ctx)
{
    origin->source = cli ? AV_SOURCE_CLI : AV_SOURCE_DEFAULT;
    origin->status = AV_ENV_SKIPPED;
    if (cli) return cli;
    if (!read) {
        origin->status = AV_ENV_UNSUPPORTED;
        return fallback;
    }

    /* Local to these token sets. Require termination even on reported success. */
    char text[sizeof "hardware"];
    for (size_t i = 0; i < sizeof text; ++i) text[i] = '?';
    origin->status = read(ctx, name, text, sizeof text);
    if (origin->status != AV_ENV_OK) return fallback;
    if (!text[0]) {
        origin->status = AV_ENV_EMPTY;
        return fallback;
    }
    size_t n = 0;
    while (n < sizeof text && text[n]) ++n;
    if (n == sizeof text) {
        origin->status = AV_ENV_TOO_LONG;
        return fallback;
    }
    for (; choices->token; ++choices) {
        size_t i = 0;
        while (i < n && text[i] == choices->token[i]) ++i;
        if (i == n && !choices->token[i]) {
            origin->source = AV_SOURCE_ENV;
            return choices->value;
        }
    }
    origin->status = AV_ENV_INVALID;
    return fallback;
}

av_config_result av_config_resolve(av_config *out, const av_config_cli *cli,
                                   const av_config_profile *profile,
                                   av_env_read read, void *ctx)
{
    if (!out || !cli) return AV_CONFIG_BAD_ARGUMENT;
    if (!valid(cli->aspect, aspects) || !valid(cli->platform, platforms) ||
        !valid(cli->emulator, emulators) || !valid(cli->host_os, systems) ||
        !valid(cli->host_arch, architectures)) return AV_CONFIG_BAD_CLI;

    if (profile) {
        if (!valid(profile->aspect, aspects)) return AV_CONFIG_BAD_PROFILE;
        if (profile->aspect && cli->aspect && profile->aspect != cli->aspect)
            return AV_CONFIG_CONFLICT;
        out->aspect.value = profile->aspect ? profile->aspect :
                            cli->aspect ? cli->aspect : AV_ASPECT_4_3;
        out->aspect.origin.source = profile->aspect ? AV_SOURCE_PROFILE :
                                    cli->aspect ? AV_SOURCE_CLI : AV_SOURCE_DEFAULT;
        out->aspect.origin.status = AV_ENV_SKIPPED;
    } else {
        out->aspect.value = resolve(&out->aspect.origin, cli->aspect, AV_ASPECT_4_3,
                                    aspects, "AgonVec$Aspect", read, ctx);
    }
    out->platform.value = resolve(&out->platform.origin, cli->platform, AV_PLATFORM_UNKNOWN,
                                  platforms, "AgonVec$Platform", read, ctx);
    out->emulator.value = resolve(&out->emulator.origin, cli->emulator, AV_EMULATOR_UNKNOWN,
                                  emulators, "AgonVec$Emulator", read, ctx);
    out->host_os.value = resolve(&out->host_os.origin, cli->host_os, AV_OS_UNKNOWN,
                                 systems, "AgonVec$HostOS", read, ctx);
    out->host_arch.value = resolve(&out->host_arch.origin, cli->host_arch, AV_ARCH_UNKNOWN,
                                   architectures, "AgonVec$HostArch", read, ctx);
    return AV_CONFIG_OK;
}
