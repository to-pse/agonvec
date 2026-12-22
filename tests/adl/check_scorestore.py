"""Exercise MOS score rotation on a disposable Fab CLI SD directory."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import sys
import tempfile

from check_env import boot


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_scorestore.py STORE15.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    zone = b"AGONZONE-HIGHSCORES-1\nZZZ,123\nEND\n"
    oids = b"AGONOIDS-HIGHSCORES-1\nOOO,456\n"
    header = b"AGONVEC-HIGHSCORES-1\nAGONZONE\n"
    backup = header + b"1\nBAK,789\nEND\n"
    fallback = header + b"1\nMID,321\nEND\n"
    ten = b"MAX,4294967295\n" * 10 + b"END\n"
    fit = header + b"010\n" + ten
    initial = {
        "z15.hi": zone, "z15.bak": backup, "z15.tmp": fit,
        "a15.tmp": oids, "b15.hi": b"bad", "b15.bak": backup,
        "m15.bak": fallback, "l15.hi": fit + b"!", "l15.bak": b"", "fit15.hi": fit,
    }
    expected = {
        "z15.hi": header + b"2\n A ,4294967295\nZZZ,123\nEND\n", "z15.bak": zone,
        "a15.his": b"AGONVEC-HIGHSCORES-1\nAGONOIDS\n1\nOOO,456\nEND\n", "a15.bak": oids,
        "b15.hi": backup, "b15.bak": backup, "m15.bak": fallback,
        "l15.hi": header + b"10\n" + ten, "l15.bak": fit,
    }
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "store15.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN store15.bin\n")
        for name, data in initial.items():
            (sd / name).write_bytes(data)
        output = boot(sys.argv[2:], sd)
        print(output)
        if output.splitlines()[-2:] != ["store15: OK", "/ *"]:
            sys.exit("Incomplete run or MOS persistence check failed")
        actual = {p.name.lower(): p.read_bytes() for p in sd.iterdir()
                  if p.suffix.lower() in (".hi", ".his", ".tmp", ".bak")}
        if actual != expected:
            sys.exit("Unexpected SD files: " + ", ".join(sorted(
                k for k in actual.keys() | expected.keys() if actual.get(k) != expected.get(k))))
        print("SD files: OK")
