"""Verify the RNG vectors and range mapping under MOS in Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_rng.py RNG23.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "rng23.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN rng23.bin\n")
        output = boot(sys.argv[2:], sd)
    if output.splitlines()[-2:] != ["rng23: OK", "/ *"]:
        sys.exit("Incomplete run or RNG check failed:\n" + output[-500:])
    print("rng23: OK")
