"""Run env04.bin on a disposable Fab CLI SD directory (MOS 3.0+)."""
# SPDX-License-Identifier: GPL-3.0-or-later
import os
from pathlib import Path
import selectors
import shutil
import subprocess
import sys
import tempfile
import time


def fixture():
    commands = []
    expected = []
    metadata = ["Platform", "Emulator", "HostOS", "HostArch"]

    def run(aspect, args=""):
        commands.append(("RUNBIN env04.bin " + args).rstrip())
        expected.append("Aspect=" + aspect)
        expected.extend(metadata)

    metadata = [key + "=unknown DEFAULT/MISSING" for key in metadata]
    run("4:3 DEFAULT/MISSING")
    commands.extend(["SET AgonVec$Aardvark 16:9", "SET AgonVec$Platform emulator"])
    metadata[0] = "Platform=emulator ENV/OK"
    run("4:3 DEFAULT/MISSING")
    commands.append("SET AgonVec$Aardvark invalid-long-neighbour")
    run("4:3 DEFAULT/MISSING")
    commands.extend(["SET aGoNvEc$AsPeCt 16:9", "SET AgonVec$Emulator fab",
                     "SET AgonVec$HostOS linux", "SET AgonVec$HostArch aarch64"])
    metadata[1:] = ["Emulator=fab ENV/OK", "HostOS=linux ENV/OK", "HostArch=aarch64 ENV/OK"]
    run("16:9 ENV/OK")
    run("4:3 CLI/SKIPPED", "--aspect 4:3")
    run("4:3 PROFILE/SKIPPED", "ref")
    for command, status in [
        ("SET AgonVec$Aspect <AV02$Absent>", "EMPTY"),
        ("SETEVAL AgonVec$Aspect 42", "BAD_TYPE"),
        ("SETMACRO AgonVec$Aspect <AgonVec$Platform>", "BAD_TYPE"),
        ("SET AgonVec$Aspect 16:9" + "x" * 96, "TOO_LONG"),
        ("SET AgonVec$Aspect 16:9x", "INVALID"),
        ("UNSET AGONVEC$ASPECT", "MISSING"),
    ]:
        commands.append(command)
        run("4:3 DEFAULT/" + status)
    commands.extend(["SET Check$Text 16:9", "SET Check$Tiny x", "SETEVAL Check$Int 42",
                     "SETMACRO Check$Macro <Check$Text>", "SET Check$Empty <AV02$Absent>",
                     "SET Check$Wide 0123456789abcdefghij", "RUNBIN env04.bin bounds"])
    expected.append("bounds: OK")
    return "\n".join(commands) + "\n", expected


def boot(command, sd):
    # Keep stdin open: the CLI exits on EOF, even during boot.
    with subprocess.Popen(command + ["-u", "--sdcard", str(sd)], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as proc:
        data = bytearray()
        try:
            with selectors.DefaultSelector() as sel:
                sel.register(proc.stdout, selectors.EVENT_READ)
                end = time.monotonic() + 60
                while len(data) < 65536 and not data.endswith(b"/ *"):
                    if not sel.select(max(0, end - time.monotonic())):
                        break
                    chunk = os.read(proc.stdout.fileno(), 4096)
                    if not chunk:
                        break
                    data.extend(chunk)
        finally:
            proc.terminate()
    return data.decode("utf-8", errors="replace")


if __name__ == "__main__":
    if len(sys.argv) < 5 or "--mos" not in sys.argv[2:]:
        sys.exit("Usage: check_env.py ENV04.BIN [LOADER ...] CLI --mos MOS3.BIN")
    binary = Path(sys.argv[1]).resolve()
    script, expected = fixture()
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        sd = Path(tmp)
        shutil.copyfile(binary, sd / "env04.bin")
        (sd / "!boot.obey").write_bytes(script.encode("ascii"))
        output = boot(sys.argv[2:], sd)
    print(output)
    if "Aspect=" not in output or not output.endswith("/ *") or "FAIL" in output:
        sys.exit("Incomplete run or failed guard check")
    actual = output[output.index("Aspect="):].splitlines()[:-1]
    if actual != expected:
        for i, (got, want) in enumerate(zip(actual, expected)):
            if got != want:
                sys.exit(f"Line {i+1}: expected {want!r}, got {got!r}")
        sys.exit(f"Expected {len(expected)} result lines, got {len(actual)}")
    print("env04: OK")
