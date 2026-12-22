"""Exercise GPIO, the keyboard map and synthetic input cases in Fab CLI."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_input.py INPUT17.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "input17.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN input17.bin --joystick=2 --controls=1button\n")
        output = boot(sys.argv[2:], sd)
    print(output)
    if "input17: GPIO=" not in output or output.splitlines()[-2:] != ["input17: OK", "/ *"]:
        sys.exit("Incomplete run or input check failed")
