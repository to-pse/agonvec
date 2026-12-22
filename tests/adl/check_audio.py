"""Verify audio packets and live GP in a disposable Fab CLI SD directory."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_audio.py AUDIO22.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "audio22.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN audio22.bin\n")
        output = boot(sys.argv[2:], sd)
    if output.splitlines()[-2:] != ["audio22: OK", "/ *"]:
        sys.exit("Incomplete run or audio check failed:\n" + output[-500:])
    print("audio22: OK")
