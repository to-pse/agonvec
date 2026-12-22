"""Pass the actual synthetic consumer's Make selection to the metadata generator."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shlex
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from report_build import generate


if __name__ == "__main__":
    (output, addon, sdk, modules, flags, game_flags, ldflags, game,
     sources, rt_sources, headers, rt_link) = sys.argv[1:]
    obj = Path(output).parent
    inputs = ["mk/agonvec.mk", "tests/adl/csv.mk", "tools/report_build.py", "tests/adl/fixture_build.py",
              "include/agonvec/version.h", "include/agonvec/benchmark_csv.h", *sources.split()]
    for source in sources.split():
        if source.endswith(".c"):
            # First dependency rule only; -MP adds empty rules below it.
            deps = (obj / source).with_suffix(".d").read_text().replace("\\\n", " ").splitlines()[0]
            for f in deps.split()[1:]:
                path = Path(f).resolve()
                if Path.cwd() in path.parents:
                    inputs.append(path.relative_to(Path.cwd()).as_posix())
    runtime = ["runtime.mk", "sources.mk", "linker.conf", "src/setflag.asm", "startup/crt0.src",
               "startup/arg_processing.c", "startup/static_exit.c", "src/textformat.c",
               "src/lib/libc/console_input.h", *rt_sources.split(),
               *(Path(p).relative_to(addon).as_posix() for p in headers.split())]
    link = [*shlex.split(ldflags), f"tests/adl/{game}.o",
            *(str(Path(s).with_suffix(".o")) for s in sources.split()),
            *(Path(f).relative_to(obj).as_posix() for f in rt_link.split())]
    spec = dict(
        components={
            "game": dict(root="tests/adl", files=[game+".c", "report_main.h"],
                         version=[game+".c", "DEMO_VERSION"]),
            "agonvec": dict(root=".", files=inputs, version=["include/agonvec/version.h", "AGONVEC_VERSION"]),
            "runtime": dict(root=addon, files=runtime, version=["runtime.mk", "AGONRUNTIME_ADDON_VERSION"]),
        },
        cc=sdk+"/bin/ez80-none-elf-clang", agondev_config=sdk+"/bin/agondev-config", sdk_release="0.23",
        profile="development", target="ez80-none-elf", modules=modules.split(),
        cflags=shlex.split(flags), settings={"adl": "1", "fixture": game},
        object_flags={game: shlex.split(game_flags), "textformat": ["-O2", "-DAGONDEV",
                      "-fno-builtin-printf", "-fno-builtin-snprintf"], "runtime": ["-Oz"],
                      "assembler": ["-march=ez80+full", "-I", addon+"/include"]},
        link=link, paths={"sdk": sdk, "output": str(obj)})
    generate(spec, output)
