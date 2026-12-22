"""Boot Fab twice on a fresh FAT16 image and compare all CSV bytes on the host."""
# SPDX-License-Identifier: GPL-3.0-or-later
import os
from pathlib import Path
import selectors
import subprocess
import sys
import tempfile
import time


def boot(command, image, log):
    # Keep stdin open until the MOS prompt, including during the boot script.
    output = bytearray()
    with subprocess.Popen(command + ["-u", "--sdcard-img", str(image)],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT) as proc:
        try:
            with selectors.DefaultSelector() as sel:
                sel.register(proc.stdout, selectors.EVENT_READ)
                end = time.monotonic() + 120
                while len(output) < 65536 and not output.endswith(b"/ *"):
                    if not sel.select(max(0, end - time.monotonic())):
                        break
                    chunk = os.read(proc.stdout.fileno(), 4096)
                    if not chunk:
                        break
                    output.extend(chunk)
        finally:
            proc.terminate()
            log.write_bytes(output)
    print(output.decode(errors="replace"))
    if not output.endswith(b"/ *") or b"CSV ERROR" in output:
        sys.exit("Boot or export failed")
    return output


if __name__ == "__main__":
    if len(sys.argv) < 6 or "--mos" not in sys.argv[3:]:
        sys.exit("Usage: check_csv.py CSV25.BIN CSVFULL.BIN [LOADER ...] CLI --mos MOS.BIN")
    session, full = map(Path, sys.argv[1:3])
    root = Path(tempfile.mkdtemp(prefix="fat-", dir=session.parent))
    print(root, flush=True)
    image = root / "card.img"
    subprocess.run(["mkfs.fat", "-C", "-F", "16", image, "32768"], check=True)
    bootfile = root / "!boot.obey"
    bootfile.write_bytes(b"RUNBIN csv25.bin\r\nRUNBIN csv25.bin\r\nRUNBIN csvfull.bin\r\n")
    old = root / "demo-session-v1-000001.csv"
    old.write_bytes(b"old,fragment")
    copy = ["mcopy", "-i", image]
    subprocess.run(copy + [session, full, bootfile, old, "::/"], check=True)
    expected = {old.name: old.read_bytes()}
    line = (b"schema,game,version,aspect,ticks,frames,score,platform\n"
            b"1,DEMO,0.1.0,4:3,7200,3600,4294967295,\n")
    header = b"row_index,row_count,value,payload\n"
    rows = [f"{i},85,16777216,".encode() + b"X" * 800 + b"\n" for i in range(1, 86)]
    for run in (1, 2):
        output = boot(sys.argv[3:], image, root / f"boot{run}.log")
        for i in (2 * run, 2 * run + 1):
            expected[f"demo-session-v1-{i:06}.csv"] = line
        expected[f"demo-bench-v2-{2 * run - 1:06}.csv"] = header + rows[0]
        expected[f"demo-bench-v2-{2 * run:06}.csv"] = header + b"".join(rows)
        dest = root / f"files{run}"
        dest.mkdir()
        subprocess.run(copy + ["::/*.csv", dest], check=True)
        actual = {f.name: f.read_bytes() for f in dest.iterdir()}
        if actual != expected or b" partial" not in output or b" full" not in output:
            sys.exit("Unexpected export: " + ", ".join(sorted(
                k for k in actual.keys() | expected.keys() if actual.get(k) != expected.get(k))))
        subprocess.run(["fsck.fat", "-n", image], check=True)
        print(f"Boot {run}: {len(actual)} files OK")
