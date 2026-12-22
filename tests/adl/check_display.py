"""Verify display geometry under MOS in Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_display.py DISPLAY10.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "display10.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN display10.bin\n")
        output = boot(sys.argv[2:], sd)
    print(output)
    if output.splitlines()[-2:] != ["display10: OK", "/ *"]:
        sys.exit("Incomplete run or display geometry check failed")
