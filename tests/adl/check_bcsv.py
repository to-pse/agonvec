"""Run both arithmetic builds and real MOS metadata exports on disposable FAT16."""
# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from check_csv import boot

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from check_bcsv import golden


def build_metadata(root, game):
    doc = json.loads((root / game / "manifest.json").read_text())
    m = doc["manifest"]
    record = json.loads((root / game / (game+".bin.json")).read_text())
    data = (root / (game+".bin")).read_bytes()
    assert len(data) == record["bytes"] and hashlib.sha256(data).hexdigest() == record["sha256"]
    assert record["build_id"] == doc["build_id"]
    values = dict(agondev_version=m["sdk"], compiler_version=m["compiler"],
                  optimization=m["optimization"], build_flags=m["flags"], build_id=doc["build_id"])
    for name in ("agonvec", "runtime"):
        for key in ("version", "commit", "dirty"):
            values[name+"_"+key] = m["components"][name][key]
    return values


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit("Usage: check_bcsv.py [LOADER ...] CLI --mos MOS.BIN")
    base = Path("build/adl/csv-links/development")
    full = base / "benchmark-benchmark_csv-cli-config-csv-csv_wide-decimal-mos_env-report_meta-report_platform"
    probes = base / "benchmark-benchmark_csv-cli-csv-csv_wide-decimal-report_meta-report_platform"
    temp = Path(tempfile.mkdtemp(dir=full, prefix="fat-"))
    print(temp, flush=True)
    image = temp / "card.img"
    subprocess.run(["mkfs.fat", "-C", "-F", "16", image, "32768"], check=True)
    copy = ["mcopy", "-i", image]
    for suffix, name in (("", "oz"), ("-O2", "o2")):
        subprocess.run(copy + [base / ("csv-csv_wide"+suffix) / "wide.bin", "::/"+name+".bin"], check=True)
    commands = [
        "RUNBIN oz.bin", "RUNBIN o2.bin", "RUNBIN ao.bin",
        "SET AgonVec$Platform emulator", "SET AgonVec$Emulator fab", "SET AgonVec$HostOS linux",
        "SET AgonVec$HostArch x86_64", "SET AgonVec$Aspect 16:9", "SET AgonVec$MOSVersion 3.0.2",
        "SET AgonVec$VDPVersion 2.16.0", "SET AgonVec$EmulatorVersion 1.3.0-beta1",
        "SET AgonVec$HardwareID " + "X"*32, "RUNBIN ao.bin", "RUNBIN az.bin", "RUNBIN az.bin a",
        "SET AgonVec$MOSVersion bad,value", "SET AgonVec$HardwareID " + "X"*33,
        "SETEVAL AgonVec$VDPVersion 42", "UNSET AgonVec$EmulatorVersion", "RUNBIN az.bin e",
        "RUNBIN aosp.bin", "RUNBIN azsp.bin",
    ]
    script = temp / "!boot.obey"
    script.write_bytes(("\r\n".join(commands)+"\r\n").encode())
    subprocess.run(copy + [full / "ao.bin", full / "az.bin", probes / "aosp.bin",
                           probes / "azsp.bin", script, "::/"], check=True)
    output = boot(sys.argv[1:], image, temp / "boot.log")
    subprocess.run(copy + ["::/*.csv", temp], check=True)
    subprocess.run(["fsck.fat", "-n", image], check=True)
    actual = {f.name: f.read_bytes() for f in temp.glob("*.csv")}
    valid = dict(platform="emulator", emulator="fab", host_os="linux", host_arch="x86_64",
                 platform_origin="ENV:OK", emulator_origin="ENV:OK", host_os_origin="ENV:OK",
                 host_arch_origin="ENV:OK")
    declarations = dict(mos_version="3.0.2", vdp_version="2.16.0", emulator_version="1.3.0-beta1",
                        hardware_id="X"*32)
    ao, az = (build_metadata(full, name) for name in ("ao", "az"))
    expected = {
        "agonoids-bench-v2-000001.csv": golden(True, "", ao),
        "agonoids-bench-v2-000002.csv": golden(True, "", ao | valid | declarations),
        "agonzone-bench-v2-000001.csv": golden(False, "", az | valid | declarations),
        "agonzone-bench-v2-000002.csv": golden(False, "a", az | valid | declarations),
        "agonzone-bench-v2-000003.csv": golden(False, "e", az | valid),
        "agonoids-bench-v2-000003.csv": golden(True),
        "agonzone-bench-v2-000004.csv": golden(False),
    }
    for name, data in expected.items():
        if actual.get(name) != data:
            (temp / (name+".expected")).write_bytes(data)
            print("Mismatch:", name)
    assert output.count(b"wide: OK") == 2 and actual == expected
    print("ADL -Oz/-O2 and seven schema-2 files: OK")
