#!/usr/bin/env python3
"""Generate immutable av_report_build data from explicit consumer build inputs."""
# SPDX-License-Identifier: GPL-3.0-or-later
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


COMPONENTS = ("game", "agonvec", "runtime", "ez80math")
BUILD_FLAGS_MAX = 768  # AV_REPORT_BUILD_FLAGS_MAX, excluding NUL
TOKEN = re.compile(r"[A-Za-z0-9._:+/@=;-]+")
OID = re.compile(r"[0-9a-f]{40}(?:[0-9a-f]{24})?")


def canonical(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=True, separators=(",", ":")).encode()


def digest(kind, value):
    h = hashlib.sha256()
    for data in (b"agonvec-report-v1", kind.encode(), canonical(value)):
        h.update(len(data).to_bytes(8, "big"))
        h.update(data)
    return h.hexdigest()


def write(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        f.write(data)
    os.replace(f.name, path)


def check(value, size=32):
    if not isinstance(value, str) or not TOKEN.fullmatch(value) or len(value) > size:
        raise ValueError(f"invalid or oversized report token: {value!r}")
    return value


def command(*args):
    return subprocess.check_output(args, text=True, stderr=subprocess.PIPE).strip()


def version(root, source):
    if not source:
        return None
    file, macro = source
    if not (root / file).is_file():
        return None
    pattern = rf'^\s*(?:#define\s+{re.escape(macro)}\s+"([^"]+)"|{re.escape(macro)}\s*:?=\s*([^\s#]+))'
    match = re.search(pattern, (root / file).read_text(), re.M)
    return check(match[1] or match[2]) if match else None


def provenance(root, paths, fingerprint, origin):
    # Never let git walk from an unpacked component into the consumer's checkout.
    if not (root / ".git").exists():
        if origin:
            doc = json.loads(Path(origin).read_text())
            if doc["format"] != 1 or not OID.fullmatch(doc["commit"]) or doc["dirty"] not in ("0", "1"):
                raise ValueError("invalid archive provenance")
            return doc["commit"], doc["dirty"] if doc["inputs"] == fingerprint else "1"
        return None, None
    args = ("git", "-C", root, "--literal-pathspecs")
    try:
        if Path(command(*args, "rev-parse", "--show-toplevel")).resolve() != root:
            raise ValueError("not a component root")
        commit = command(*args, "rev-parse", "--verify", "HEAD")
        if not OID.fullmatch(commit):
            raise ValueError("invalid Git object ID")
        status = command(*args, "status", "--porcelain=v1", "--untracked-files=all",
                         "--ignore-submodules=all", "--", *paths)
        return commit, "1" if status else "0"
    except (OSError, subprocess.CalledProcessError):
        return None, None


def inspect_component(spec, output):
    root = Path(spec["root"]).resolve(strict=True)
    paths = set(spec["files"])
    generated = set(spec.get("generated", []))
    paths.update(generated)
    src = spec.get("version")
    if src:
        paths.add(src[0])
    hashes, tracked = {}, []
    for name in sorted(paths):
        p = Path(name)
        if p.is_absolute() or ".." in p.parts or p.as_posix() != name:
            raise ValueError(f"expected a component-relative path: {name}")
        if p.match("ERGEBNIS*.md") or p.parts[0] == ".git" or p.suffix in (".o", ".map", ".d"):
            continue
        if name not in generated:
            if p.parts[0] in ("build", "obj"):
                continue
            tracked.append(name)
        path = root / p
        if output in path.resolve().parents:
            raise ValueError("metadata cannot include its own output")
        if src and name == src[0] and not path.exists():
            continue
        hashes[name] = hashlib.sha256(path.read_bytes()).hexdigest()
    if not hashes:
        raise ValueError("component has no build inputs")
    fingerprint = digest("inputs", hashes)
    commit, dirty = provenance(root, tracked, fingerprint, spec.get("origin"))
    if not tracked and (root / ".git").exists():
        commit, dirty = None, None
    return dict(files=hashes, inputs=fingerprint, version=version(root, src), commit=commit, dirty=dirty)


def gitlinks(roots, components):
    for name, root in roots.items():
        parent = components[name]
        if not parent["commit"] or not (root / ".git").exists():
            continue
        for key, child in roots.items():
            if root == child or root not in child.parents:
                continue
            rel = child.relative_to(root).as_posix()
            args = ("git", "-C", root, "--literal-pathspecs")
            try:
                tree = command(*args, "ls-tree", "HEAD", "--", rel)
                staged = command(*args, "ls-files", "--stage", "--", rel)
            except (OSError, subprocess.CalledProcessError):
                parent["dirty"] = None
                continue
            if not (tree.startswith("160000 ") or staged.startswith("160000 ")):
                continue
            actual = components[key]["commit"]
            if not tree.startswith("160000 ") or not staged.startswith("160000 "):
                parent["dirty"] = "1"
            elif tree.split()[2] != staged.split()[1] or (actual and tree.split()[2] != actual):
                parent["dirty"] = "1"
            elif not actual and parent["dirty"] == "0":
                parent["dirty"] = None


def compiler_info(spec):
    first = command(spec["cc"], "--version").splitlines()[0]
    match = re.search(r"(\S+) version ([\w.+-]+)", first)
    compiler = check("-".join(match.groups()), 64) if match else None
    if not compiler and ("gcc" in first or first.startswith("cc ")):
        compiler = check("gcc-" + command(spec["cc"], "-dumpfullversion"), 64)
    sdk = None
    if spec.get("agondev_config"):
        tool = spec["agondev_config"]
        prefix = Path(command(tool, "--prefix")).resolve()
        makefile = Path(command(tool, "--makefile")).resolve(strict=True)
        if makefile != prefix / "config/makefile.inc" or Path(spec["cc"]).resolve().parent != prefix / "bin":
            raise ValueError("inconsistent SDK selection")
        # A release declaration is supplied by the packager, not config --version.
        if spec.get("sdk_release"):
            sdk = check(spec["sdk_release"])
    return compiler, first, sdk


def effective(args):
    flags = {}
    it = iter(args)
    for arg in it:
        if arg in ("-D", "-U"):
            arg += next(it, "")
        if re.fullmatch(r"-O(?:[0-3szg]|fast)?", arg):
            flags["opt"] = arg
        if arg.startswith(("-D", "-U")):
            name, _, value = arg[2:].partition("=")
            flags["def." + name] = "undef" if arg[1] == "U" else value or "1"
    return flags


def settings(spec):
    flags = dict(spec["settings"])
    flags["target"] = spec["target"]
    flags["modules"] = "+".join(sorted(set(spec["modules"])))
    flags.update(effective(spec["cflags"]))
    for name, args in spec.get("object_flags", {}).items():
        for key, value in effective(args).items():
            if flags.get(key) != value:
                flags[name + "." + key] = value
    for key, value in flags.items():
        if not re.fullmatch(r"[A-Za-z0-9_.-]+", key) or ";" in value or value.startswith("/"):
            raise ValueError("invalid flag or local path")
        check(value, BUILD_FLAGS_MAX)
    summary = check(";".join(f"{k}={v}" for k, v in sorted(flags.items())), BUILD_FLAGS_MAX)
    return flags.get("opt"), summary


def generate(spec, output):
    output = Path(output).resolve()
    roots = {k: Path(v["root"]).resolve() for k, v in spec["components"].items()}
    if not roots or set(roots) - set(COMPONENTS):
        raise ValueError("unexpected component list")
    components = {k: inspect_component(v, output) for k, v in spec["components"].items()}
    gitlinks(roots, components)
    compiler, tool, sdk = compiler_info(spec)
    opt, flags = settings(spec)
    profile = check(spec["profile"])
    # Ordered arguments use logical names. Replace known absolute roots, longest first.
    aliases = {**roots, **{k: Path(v).resolve() for k, v in spec.get("paths", {}).items()}}
    replacements = {}
    for name, path in aliases.items():
        replacements[str(path)] = "@" + name
        rel = os.path.relpath(path)
        if rel != ".":
            replacements[rel + "/"] = "@" + name + "/"

    def normalize(arg):
        for path, replacement in sorted(replacements.items(), key=lambda item: -len(item[0])):
            arg = arg.replace(path, replacement)
        return arg

    manifest = dict(format=1, components=components, compiler=compiler, tool=tool,
                    sdk=sdk, profile=profile, optimization=opt, flags=flags,
                    modules=sorted(set(spec["modules"])), target=spec["target"])
    for key in ("cflags", "link"):
        manifest[key] = [normalize(a) for a in spec[key]]
    manifest["object_flags"] = {k: [normalize(a) for a in v]
                                for k, v in spec.get("object_flags", {}).items()}
    build_id = digest("build", manifest)

    def string(value):
        return json.dumps(value) if value is not None else "NULL"

    lines = ["/* Generated by report_build.py; do not edit. */", '#include <agonvec/report_meta.h>',
             "static const av_report_build report_build = {"]
    for name in COMPONENTS:
        component = components.get(name, {})
        values = [string(component.get(k)) for k in ("version", "commit", "dirty")]
        lines.append("    {" + ", ".join(values) + "},")
        if component.get("commit") and component["dirty"] is not None:
            origin = {k: component[k] for k in ("commit", "dirty", "inputs")}
            write(output / (name + ".origin.json"), canonical(dict(format=1, **origin)) + b"\n")
        else:
            (output / (name + ".origin.json")).unlink(missing_ok=True)
    lines += ["    " + ", ".join(map(string, [sdk, compiler, profile, opt, flags, build_id])) + ", 0", "};", ""]
    write(output / "report_build.h", "\n".join(lines).encode())
    write(output / "manifest.json", canonical(dict(build_id=build_id, manifest=manifest)) + b"\n")


def artifact(output, binary):
    data = binary.read_bytes()
    doc = json.loads((output / "manifest.json").read_text())
    if digest("build", doc["manifest"]) != doc["build_id"]:
        raise ValueError("inconsistent manifest")
    record = dict(build_id=doc["build_id"], binary=binary.name, bytes=len(data),
                  sha256=hashlib.sha256(data).hexdigest())
    write(output / (binary.name + ".json"), canonical(record) + b"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--spec", type=Path)
    mode.add_argument("--artifact", type=Path)
    args = parser.parse_args()
    if args.spec:
        generate(json.loads(args.spec.read_text()), args.output)
    else:
        artifact(args.output, args.artifact)
