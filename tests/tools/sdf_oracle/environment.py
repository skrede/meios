#!/usr/bin/env python3
"""Builds the environment in which libsdformat can be asked, from committed hashes alone, and proves that it answers.

Needs the standard library, a network and Linux on x86-64. It writes below its root and nowhere else.
"""
import re
import os
import sys
import json
import shutil
import hashlib
import argparse
import platform
import subprocess
import importlib.util
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
LOCK = HERE / "explicit-linux-64.lock"
CASE = HERE / "cases" / "joint_child_frame.sdf"
ROOT = HERE.parents[2] / "build" / "sdf-oracle"

MICROMAMBA = ("https://github.com/mamba-org/micromamba-releases/releases/download/2.10.0-1/micromamba-linux-64",
              "73ffc9f5294c552c6abf3c647a014e3076a19e6dccd01286302e923a1cba9d1d")
# conda-forge's packages. The project named sdformat on PyPI is an unrelated one.
PINS = (("libsdformat", "16.1.0", "py312h1d68011_3",
         "002b41f18fbb19935cf42b7af165d5799de2b9029f1f2b579b703dfa271bd2c7"),
        ("sdformat-python", "16.1.0", "py312h46dfc19_3",
         "136f3c2936ebb6417722ae595dc96765a3137548f72e1ec54e23b447ac959495"))
ENTRY = re.compile(r"(https://conda\.anaconda\.org/conda-forge/(?:linux-64|noarch)/([0-9A-Za-z_][0-9A-Za-z_.+!-]*))"
                   r"#sha256:([0-9a-f]{64})")
# The joint stands at 1 1 10 in the model and its parent at 0 0 1; nothing is turned.
POSE = (1.0, 1.0, 9.0, 0.0, 0.0, 0.0)


def fail(message, *values):
    sys.exit("sdf oracle: " + message.format(*values))


def supported(system, machine):
    return (system, machine) == ("Linux", "x86_64")


def entries(text):
    lines = text.splitlines()
    if "@EXPLICIT" not in lines:
        fail("the lock has no line @EXPLICIT")
    start = lines.index("@EXPLICIT")
    for line in lines[:start]:
        if line and not line.startswith("#"):
            fail("the lock holds {!r} before @EXPLICIT", line)
    for line in lines[start + 1:]:
        if not ENTRY.fullmatch(line):
            fail("the lock holds {!r}, which is no archive of conda-forge with its sha256", line)
    return lines[start + 1:]


def stamped(lock):
    return hashlib.sha256("\n".join(lock).encode("ascii")).hexdigest()


def stored(stream, digest, place):
    part = place.with_name(place.name + ".part")
    place.unlink(missing_ok=True)
    have = hashlib.sha256()
    try:
        with open(part, "wb") as out:
            while block := stream.read(1 << 20):
                have.update(block)
                out.write(block)
        if have.hexdigest() != digest:
            fail("{} has the sha256 {}, where {} is pinned; it was deleted", place.name, have.hexdigest(), digest)
        os.replace(part, place)
    finally:
        part.unlink(missing_ok=True)
    return place


def fetched(url, digest, place):
    if place.is_file():
        with open(place, "rb") as kept:
            if hashlib.file_digest(kept, "sha256").hexdigest() == digest:
                return place
    place.parent.mkdir(parents=True, exist_ok=True)
    try:
        with urllib.request.urlopen(url, timeout=60) as stream:
            return stored(stream, digest, place)
    except OSError as error:
        fail("{} could not be fetched: {}", url, error)


def isolated(root):
    home = root / "home"
    home.mkdir(parents=True, exist_ok=True)
    return {"HOME": str(home), "MAMBA_ROOT_PREFIX": str(home / "micromamba"), "CONDA_PKGS_DIRS": str(root / "pkgs"),
            "PATH": "/usr/bin:/bin", "LC_ALL": "C.UTF-8"}


def micromamba(root, *arguments, **options):
    program = fetched(*MICROMAMBA, root / "bin" / "micromamba")
    program.chmod(0o755)
    return subprocess.run([str(program), "create", "--yes", "--no-rc", *arguments], env=isolated(root), **options)


def solved(root):
    specs = ["{}={}={}".format(name, version, build) for name, version, build, _ in PINS] + ["python=3.12"]
    answer = micromamba(root, "--dry-run", "--json", "--override-channels", "--strict-channel-priority",
                        "--channel", "https://conda.anaconda.org/conda-forge", "--platform", "linux-64",
                        "--prefix", str(root / "solved"), *specs, capture_output=True, text=True)
    if answer.returncode != 0:
        fail("the solver found no environment: {}", (answer.stderr or answer.stdout).strip())
    lines = sorted("{url}#sha256:{sha256}".format(**one) for one in json.loads(answer.stdout)["actions"]["LINK"])
    head = "# Written by environment.py --solve, a dry run of micromamba 2.10.0-1 over conda-forge alone, for:\n"
    text = head + "".join("#   {}\n".format(one) for one in specs) + "@EXPLICIT\n" + "\n".join(lines) + "\n"
    entries(text)
    return text


def built(root, lock):
    for name in ("env", "pkgs"):
        shutil.rmtree(root / name, ignore_errors=True)
    local = ["@EXPLICIT"]
    for url, name, digest in (ENTRY.fullmatch(line).groups() for line in lock):
        local.append("{}#sha256:{}".format(fetched(url, digest, root / "archives" / name).as_uri(), digest))
    listing = root / "archives.lock"
    listing.write_text("\n".join(local) + "\n", encoding="ascii")
    if micromamba(root, "--quiet", "--offline", "--prefix", str(root / "env"), "--file", str(listing)).returncode != 0:
        fail("micromamba could not build the environment in {}", root)


def ready(root):
    root = root.resolve()
    lock = entries(LOCK.read_text(encoding="ascii"))
    stamp, python = root / "stamp", root / "env" / "bin" / "python"
    if not (stamp.is_file() and python.exists() and stamp.read_text(encoding="ascii") == stamped(lock)):
        stamp.unlink(missing_ok=True)
        built(root, lock)
        stamp.write_text(stamped(lock), encoding="ascii")
    return python


def recorded(meta):
    records = [json.loads(one.read_text(encoding="utf-8")) for one in sorted(meta.glob("*.json"))]
    held = {one["name"]: one for one in records}
    for name, *pin in PINS:
        have = [held.get(name, {}).get(key) for key in ("version", "build", "sha256")]
        if have != pin:
            fail("the environment holds {} as {}, where {} is pinned", name, have, pin)
    return held


# A module of the same name that another installer put into the environment lies below the prefix too.
def installed(origin, prefix, files):
    origin, prefix = origin.resolve(), prefix.resolve()
    if not origin.is_relative_to(prefix) or origin.relative_to(prefix).as_posix() not in files:
        fail("sdformat would be imported from {}, which is no file of the pinned package in {}", origin, prefix)


def proof():
    prefix = Path(sys.prefix)
    held = recorded(prefix / "conda-meta")
    installed(Path(importlib.util.find_spec("sdformat").origin), prefix, held["sdformat-python"]["files"])
    sdformat = importlib.import_module("sdformat")
    root = sdformat.Root()
    root.load(str(CASE))
    pose = root.model().joint_by_name("hold").semantic_pose().resolve("parent")
    have = tuple(float(value) for value in (*pose.pos(), *pose.rot().euler()))
    if any(abs(one - other) > 1e-12 for one, other in zip(have, POSE)):
        fail("the pose of the joint is {}, where {} was worked out", have, POSE)
    print(*("{} {} {}".format(*pin[:3]) for pin in PINS), sep="\n")
    print("pose", *("{:g}".format(value) for value in have[:3]))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=ROOT, help="directory everything is written into")
    parser.add_argument("--prove", action="store_true", help="resolve the pose of a joint in the environment")
    parser.add_argument("--solve", action="store_true", help="print a fresh lock and install nothing")
    args = parser.parse_args(argv)
    if not supported(platform.system(), platform.machine()):
        fail("the environment exists for Linux on x86-64 alone; nothing was fetched")
    root = args.root.resolve()
    if args.solve:
        sys.stdout.write(solved(root))
    elif not args.prove:
        print(ready(root))
    elif Path(sys.prefix).resolve() == root / "env":
        proof()
    else:
        return subprocess.run([str(ready(root)), "-I", str(Path(__file__).resolve()), "--prove", "--root", str(root)],
                              env=isolated(root)).returncode
    return 0


if __name__ == "__main__":
    sys.exit(main())
