"""Exercise MOS score rotation on a disposable Fab CLI SD directory or FAT16 image."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from check_env import boot
from check_csv import boot as boot_image


def image_run(command, sd):
    image = sd / "card.img"
    inputs = list(sd.iterdir())
    subprocess.run(["mkfs.fat", "-C", "-F", "16", image, "32768"], check=True)
    copy = ["mcopy", "-i", image]
    subprocess.run(copy + [*inputs, "::/"], check=True)
    output = boot_image(command, image, sd / "boot.log")
    if b"store15: OK" not in output:
        sys.exit("MOS persistence check failed")
    after = sd / "after"
    after.mkdir()
    subprocess.run(copy + ["::/*", after], check=True)
    subprocess.run(["fsck.fat", "-n", image], check=True)
    return after


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_scorestore.py STORE15.BIN [--image] [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    zone = b"AGONZONE-HIGHSCORES-1\nZZZ,123\nEND\n"
    oids = b"AGONOIDS-HIGHSCORES-1\nOOO,456\n"
    header = b"AGONVEC-HIGHSCORES-1\nAGONZONE\n"
    backup = header + b"1\nBAK,789\nEND\n"
    fallback = header + b"1\nMID,321\nEND\n"
    ten = b"MAX,4294967295\n" * 10 + b"END\n"
    fit = header + b"010\n" + ten
    legacy = b"AGONOIDS-HIGHSCORES-1\r\n"
    pair = legacy + b"AAA,900\r\nBBB,700\r\n"
    spare = legacy + b"OLD,500\r\n"
    full = legacy + b"MAX,4294967295\r\n" * 10
    v1 = b"AGONVEC-HIGHSCORES-1\nAGONOIDS\n"
    recovered = v1 + b"1\nOLD,500\nEND\n"
    initial = {
        "z15.hi": zone, "z15.bak": backup, "z15.tmp": fit,
        "a15.tmp": oids, "b15.hi": b"bad", "b15.bak": backup,
        "m15.bak": fallback, "l15.hi": fit + b"!", "l15.bak": b"", "fit15.hi": fit,
        "full.his": full, "pair.his": pair, "pair.bak": spare,
        "recover.his": b"bad", "recover.bak": spare, "sole.tmp": spare,
        "mixed.his": legacy + b"AAA,900\nBBB,700\r\n", "mixed.bak": recovered,
    }
    expected = {
        "z15.hi": header + b"2\n A ,4294967295\nZZZ,123\nEND\n", "z15.bak": zone,
        "a15.his": b"AGONVEC-HIGHSCORES-1\nAGONOIDS\n1\nOOO,456\nEND\n", "a15.bak": oids,
        "b15.hi": backup, "b15.bak": backup, "m15.bak": fallback,
        "l15.hi": header + b"10\n" + ten, "l15.bak": fit,
        "full.his": full, "pair.bak": pair,
        "pair.his": v1 + b"3\nAAA,900\nNEW,800\nBBB,700\nEND\n",
        "recover.his": recovered, "recover.bak": spare,
        "sole.his": recovered, "sole.bak": spare,
        "mixed.his": v1 + b"3\nAAA,900\nBBB,700\nTIE,700\nEND\n",
        "mixed.bak": v1 + b"2\nAAA,900\nBBB,700\nEND\n",
    }
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "store15.bin")
        (sd / "!boot.obey").write_bytes(b"RUNBIN store15.bin\n")
        for name, data in initial.items():
            (sd / name).write_bytes(data)
        if sys.argv[2] == "--image":
            sd = image_run(sys.argv[3:], sd)
        else:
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
