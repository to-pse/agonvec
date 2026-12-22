"""Check provenance in disposable local clones and source exports; no commits."""
# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from report_build import BUILD_FLAGS_MAX, artifact, generate


def git(root, *args):
    return subprocess.check_output(["git", "-C", root, *args], text=True).strip()


def test(tmp):
    root = tmp / "game"
    git(".", "clone", "-q", "--shared", ".", str(root))
    out = tmp / "out"
    files = ["include/agonvec/version.h", "src/config.c", "ERGEBNIS-ignored.md"]
    game = dict(root=root, files=files, version=[files[0], "AGONVEC_VERSION"])
    spec = dict(components={"game": game}, profile="development", cc=shutil.which("cc"),
                cflags=["-O2", "-DTEST=1", "-Oz", "-I"+str(root)+"/include"],
                target="ez80-none-elf", modules=["csv", "report_meta"], settings={"adl": "1"},
                link=["main.o", "libagon.a"])

    def run(dirty):
        generate(spec, out)
        doc = json.loads((out / "manifest.json").read_bytes())
        m = doc["manifest"]
        assert m["components"]["game"]["dirty"] == dirty
        data = json.dumps(m, sort_keys=True, separators=(",", ":")).encode()
        framed = b"".join(len(p).to_bytes(8, "big")+p for p in (b"agonvec-report-v1", b"build", data))
        assert hashlib.sha256(framed).hexdigest() == doc["build_id"]
        assert str(tmp).encode() not in data and m["optimization"] == "-Oz"
        assert doc["build_id"] in (out / "report_build.h").read_text()
        return doc["build_id"]

    clean = run("0")
    original = (out / "report_build.h").stat().st_mtime_ns
    (root / files[-1]).write_text("private change")
    files.reverse()
    spec["modules"].reverse()
    assert run("0") == clean and (out / "report_build.h").stat().st_mtime_ns == original
    origin = tmp / "origin.json"
    shutil.copyfile(out / "game.origin.json", origin)
    src = root / "src/config.c"
    src.write_text("first")
    dirty1 = run("1")
    git(root, "add", "src/config.c")
    assert run("1") == dirty1
    src.write_text("second")
    assert len({clean, dirty1, run("1")}) == 3
    git(root, "restore", "--source=HEAD", "--staged", "--worktree", "src/config.c")
    extra = root / "new-source.c"
    extra.write_text("untracked")
    files.append(extra.name)
    assert run("1") != clean
    files.pop()
    spec["link"].reverse()
    assert run("0") != clean
    spec["link"].reverse()
    spec["cflags"].append("-DTEST=2")
    assert run("0") != clean
    spec["cflags"].pop()
    generated = root / "build" / "data.inc"
    generated.parent.mkdir()
    generated.write_text("asset")
    game["generated"] = ["build/data.inc"]
    first = run("0")
    generated.write_text("asset2")
    assert first != run("0")
    del game["generated"]
    child = root / "vendor"
    git(".", "clone", "-q", "--shared", ".", str(child))
    git(root, "update-index", "--add", "--cacheinfo", "160000", git(child, "rev-parse", "HEAD"), "vendor")
    spec["components"]["agonvec"] = dict(root=child, files=["src/config.c"])
    before = run("1")
    git(child, "checkout", "-q", "--detach", "HEAD^")
    assert run("1") != before
    del spec["components"]["agonvec"]
    # Archive nested in a real checkout must not inherit its parent's HEAD.
    archive = root / "archive"
    for name in files:
        (archive / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / name, archive / name)
    game["root"] = archive
    spec["cflags"][-1] = "-I"+str(archive)+"/include"
    run(None)
    assert json.loads((out / "manifest.json").read_text())["manifest"]["components"]["game"]["commit"] is None
    game["origin"] = origin
    assert run("0") == clean
    (archive / "src/config.c").write_text("modified")
    assert run("1") != clean
    (archive / "include/agonvec/version.h").unlink()
    build = run("1")
    assert json.loads((out / "manifest.json").read_text())["manifest"]["components"]["game"]["version"] is None
    binary = tmp / "report.bin"
    binary.write_bytes(b"test\0")
    artifact(out, binary)
    assert json.loads((out / "report.bin.json").read_text()) == dict(
        binary="report.bin", bytes=5, build_id=build, sha256=hashlib.sha256(b"test\0").hexdigest())
    # Exercise the complete sorted summary, including separators and prefixes.
    prefix = "adl=1;def.TEST=1;modules=csv+report_meta;opt=-Oz;target=ez80-none-elf;z="
    assert BUILD_FLAGS_MAX == 768
    for size in (384, 385, 768):
        value = "x" * (size - len(prefix))
        spec["settings"]["z"] = value
        run("1")
        flags = json.loads((out / "manifest.json").read_bytes())["manifest"]["flags"]
        assert flags == prefix + value and f'"{flags}"' in (out / "report_build.h").read_text()
    previous = {f: f.read_bytes() for f in (out / "report_build.h", out / "manifest.json")}
    for value in ["bad space", "x" * (767 - len(prefix)) + ",", "x" * (769 - len(prefix)), "x" * 769]:
        spec["settings"]["z"] = value
        try:
            generate(spec, out)
        except ValueError:
            assert all(f.read_bytes() == data for f, data in previous.items())
            continue
        raise AssertionError("invalid flag accepted")
    print("report build: OK")


if __name__ == "__main__":
    Path("build").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir="build") as directory:
        test(Path(directory).resolve())
