"""Verify benchmark profiles or step counters with real MOS arguments in Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


PROFILE_CASES = [
    ("--seed=123", "off"),
    ("--benchmark", "quick ref 3600 42"),
    ("--benchmark=full", "full ref 16777216 123"),
    ("--benchmark=quick --benchmark-steps=3600 --seed=42", "quick ref 3600 42"),
    ("--benchmark-steps=4294967295 --benchmark --seed=65535", "quick modified 4294967295 65535"),
    ("--benchmark=extra", "extra other 0 0"),
    ("--benchmark=full --benchmark-steps=1", "steps denied"),
    ("--benchmark=", "parse error"),
]

RUN_CASES = [
    (f"--benchmark --benchmark-steps={budget}", f"{budget:08X}")
    for budget in (1, 2, 0x00FFFFFF, 0x01000000, 0x01000001, 0xFFFFFFFE, 0xFFFFFFFF)
]


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_benchmark.py {bench06,bench07}.bin [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    name = binary.stem.lower()
    if name not in ("bench06", "bench07"):
        sys.exit("Expected bench06.bin or bench07.bin")
    cases = PROFILE_CASES if name == "bench06" else RUN_CASES
    script = "".join(f"RUNBIN {name}.bin {args}\n" for args, _ in cases)
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / f"{name}.bin")
        (sd / "!boot.obey").write_bytes(script.encode("ascii"))
        output = boot(sys.argv[2:], sd)
    print(output)
    expected = [f"{name}: {result}" for _, result in cases] + ["/ *"]
    if output.splitlines()[-len(expected):] != expected:
        sys.exit("Incomplete run or unexpected benchmark results")
    print(f"{name}: OK")
