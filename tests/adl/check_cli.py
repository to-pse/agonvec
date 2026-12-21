"""Exercise the real MOS argument vector and decimal boundaries in Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


def fixture():
    commands = []
    expected = []
    header = Path(__file__).resolve().parents[2] / "include/agonvec/version.h"
    version = next(line.split('"')[1] for line in header.read_text().splitlines()
                   if line.startswith("#define AGONVEC_VERSION "))

    def run(args, result):
        commands.append(("RUNBIN cli05.bin " + args).rstrip())
        expected.append("decimal OK")
        expected.extend(result.splitlines())

    run("", "4:3 DEFAULT seed=0 lives=0")
    commands.append("SET AgonVec$Aspect 16:9")
    run("", "16:9 ENV seed=0 lives=0")
    run("--seed=65535 --aspect=4:3 --lives=99", "4:3 CLI seed=65535 lives=99")
    run("--seed=42 --seed=00001 --aspect=16:9", "16:9 CLI seed=1 lives=0")
    run("--seed=65536", "invalid 1")
    run("--seed=4294967297", "invalid 1")
    run("--aspect=16:9x", "invalid 1")
    run("--lives=1 --seed", "missing 2")
    run("--benchmark", "unknown 1")
    run("--version", "CLI05 1\nagonvec " + version)
    run("--help", """--help  Show options
--version  Show versions
--aspect=4:3|16:9  Display ratio
--seed=N  Fixed seed 1..65535
--lives=N  1..99""")
    return "\n".join(commands) + "\n", expected


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_cli.py CLI05.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    script, expected = fixture()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "cli05.bin")
        (sd / "!boot.obey").write_bytes(script.encode("ascii"))
        output = boot(sys.argv[2:], sd)
    print(output)
    if "decimal OK" not in output or "FAIL" in output or not output.endswith("/ *"):
        sys.exit("Incomplete run or target check failed")
    if output[output.index("decimal OK"):].splitlines()[:-1] != expected:
        sys.exit("Unexpected CLI results")
    print("cli05: OK")
