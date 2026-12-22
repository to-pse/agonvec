"""Verify resident packets with a local buffer fixture and live GP on Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_resident.py {res20,text21}.bin [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    name = binary.stem.lower()
    if name not in ("res20", "text21"):
        sys.exit("Expected res20.bin or text21.bin")
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / (name + ".bin"))
        (sd / "!boot.obey").write_text(f"RUNBIN {name}.bin\n")
        output = boot(sys.argv[2:], sd)
    if output.splitlines()[-2:] != [name + ": OK", "/ *"]:
        sys.exit("Incomplete run or resident check failed:\n" + output[-500:])
    print(name + ": OK")
