"""Verify binary writes, GP echoes and missing point reply on Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_vdp.py VDP19.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "vdp19.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN vdp19.bin\n")
        output = boot(sys.argv[2:], sd)
    if output.splitlines()[-2:] != ["vdp19: OK", "/ *"] or "VDP19" not in output.splitlines():
        sys.exit("Incomplete run or VDP check failed:\n" + output[-500:])
    print("vdp19: OK")
