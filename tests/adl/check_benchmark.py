"""Verify benchmark profile selection with real MOS arguments in Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


CASES = [
    ("--seed=123", "off"),
    ("--benchmark", "quick ref 3600 42"),
    ("--benchmark=full", "full ref 16777216 123"),
    ("--benchmark=quick --benchmark-steps=3600 --seed=42", "quick ref 3600 42"),
    ("--benchmark-steps=4294967295 --benchmark --seed=65535", "quick modified 4294967295 65535"),
    ("--benchmark=extra", "extra other 0 0"),
    ("--benchmark=full --benchmark-steps=1", "steps denied"),
    ("--benchmark=", "parse error"),
]


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_benchmark.py BENCH06.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    script = "".join(f"RUNBIN bench06.bin {args}\n" for args, _ in CASES)
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "bench06.bin")
        (sd / "!boot.obey").write_bytes(script.encode("ascii"))
        output = boot(sys.argv[2:], sd)
    print(output)
    expected = ["bench06: " + result for _, result in CASES] + ["/ *"]
    if output.splitlines()[-len(expected):] != expected:
        sys.exit("Incomplete run or unexpected benchmark results")
    print("bench06: OK")
