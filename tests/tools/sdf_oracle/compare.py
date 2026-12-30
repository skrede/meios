#!/usr/bin/env python3
"""Compares what meios delivers for SDF files with what libsdformat resolves.

A difference is a warning and leaves the status 0; it has to be judged against the specification. Any other status says
that the comparison did not take place as a whole.
"""
import io
import sys
import argparse
import platform
import subprocess
from pathlib import Path, PurePosixPath

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import loops
import report
import records
import environment
import public_models
from environment import fail
from placement import gap

REPO = HERE.parents[2]
DUMP = REPO / "build" / "dev" / "tests" / "sdf_record_dump"
KNOWN = HERE / "expected_differences.tsv"
CASES = HERE / "cases"
FIXTURES = REPO / "tests" / "fixtures" / "sdf"
PROFILE = FIXTURES / "profile"
WHOLE = (CASES, FIXTURES / "bb8", FIXTURES / "four_bar")
# The documents of the profile on poses, frames and joints.
STEMS = ("pose_", "visual_pose_", "collision_pose_", "inertial_pose_", "model_pose", "canonical_link", "frame", "joint",
         "two_free_links", "free_link", "link_named_like_model")


def committed():
    found = []
    for folder, stem in (*((folder, "") for folder in WHOLE), *((PROFILE, stem) for stem in STEMS)):
        held = sorted(folder.glob(stem + "*.sdf"))
        if not held:
            fail("{} holds no document that begins with {!r}", folder, stem)
        found += held
    return found


def listed(text):
    entries = []
    for line in text.splitlines():
        if line and not line.startswith("#"):
            fields = line.split("\t")
            if len(fields) != 4 or not all(one.strip() for one in fields):
                fail("the list of known differences holds {!r}, where file, quantity, reason and source belong", line)
            entries.append(report.known(PurePosixPath(fields[0]), *fields[1:]))
    return entries


# A fetched file lies below a directory the caller chose, so an entry names the end of a path.
def concerns(entry, path):
    return path.parts[-len(entry.path.parts):] == entry.path.parts


def gone(entry):
    fetched = public_models.listed(public_models.LIST.read_text(encoding="ascii"))
    return not (REPO / entry.path).is_file() and entry.path not in {one.place(PurePosixPath()) for one in fetched}


def names(ours, theirs):
    if ours["verdict"] != theirs["verdict"]:
        return ["verdict"]
    return [one for one in {**ours, **theirs} if one not in ("why", "closed")]


def differences(ours, theirs):
    if ours["verdict"] != theirs["verdict"]:
        have, other = (": ".join((side["verdict"], *side.get("why", ()))) for side in (ours, theirs))
        yield report.difference(" ".join(("verdict", *ours.get("why", ()))), report.shown(have), report.shown(other), "one refuses")
        return
    for name in names(ours, theirs):
        have, other = (report.spelled(side[name]) if name in side else "nothing" for side in (ours, theirs))
        apart = gap(ours[name], theirs[name]) if name in ours and name in theirs else "on one side only"
        if apart is not None:
            yield report.difference(report.shown(name), have, other, apart)


def judged(path, ours, theirs, entries):
    found = list(differences(ours, theirs))
    mine = [one for one in entries if concerns(one, path)]
    held, wanted = {one.quantity for one in mine}, {one.quantity for one in found}
    return report.result(path, len(names(ours, theirs)), [one for one in found if one.quantity not in held],
                         [one for one in mine if one.quantity in wanted],
                         [one for one in mine if one.quantity not in wanted])


# A document of the profile may be there to be refused. Any other one that both refuse was not compared.
def check_accepted(path, ours, theirs):
    if ours["verdict"] == theirs["verdict"] == "refused" and path.parent != PROFILE:
        fail("both refuse {}, which is there to be compared: {}", path, ", ".join((*ours["why"], *theirs["why"])))


def compared(files, entries, ours_of, theirs_of, out, summary):
    results = []
    for path in files:
        if not path.is_file():
            fail("{} is no file", path)
        ours = ours_of(path)
        theirs = theirs_of(path, ours.get("closed"))
        check_accepted(path, ours, theirs)
        results.append(judged(path, ours, theirs, entries))
    if not results or len(results) != len(files):
        fail("{} files were given, and {} compared", len(files), len(results))
    report.written(results, [one for one in entries if gone(one)], out, summary)
    return results


def described(text):
    code, held = records.parsed(text)
    if code:
        return {"verdict": "refused", "why": (code,)}
    return {"verdict": "accepted", "closed": loops.closing(held), **records.quantities(held)}


def dumped(dump, path):
    try:
        done = subprocess.run([str(dump), str(path)], capture_output=True, timeout=60)
    except (OSError, subprocess.TimeoutExpired) as error:
        fail("{} did not run: {}", dump, error)
    if done.returncode != 0:
        fail("{} ended with {} for {}: {}", dump, done.returncode, path, done.stderr.decode("utf-8", "replace").strip())
    return described(done.stdout.decode("ascii"))


def resolved(path, closed):
    import reference
    model, why = reference.loaded(path)
    if model is None:
        return {"verdict": "refused", "why": (why,)}
    return {"verdict": "accepted", **({} if closed is None else reference.quantities(model, closed))}


def inside(args):
    summary = io.StringIO()
    entries = listed(KNOWN.read_text(encoding="utf-8")) if KNOWN.is_file() else []
    results = compared(args.files, entries, lambda path: dumped(args.dump, path), resolved, sys.stdout, summary)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8", newline="\n") as out:
            out.write(summary.getvalue())
    if all(one.count == 1 for one in results):
        fail("no document was accepted by both, so nothing but verdicts was compared")


# The library writes to the standard error and quotes the document there, so each of its lines is shown with a prefix, and
# all of them before the verdicts.
def outside(args):
    command = [str(environment.ready(args.root)), "-I", str(Path(__file__).resolve()), "--root", str(args.root),
               "--dump", str(args.dump), *(["--summary", str(args.summary)] if args.summary else []),
               "--", *map(str, args.files)]
    try:
        done = subprocess.run(command, env=environment.isolated(args.root), capture_output=True, timeout=1200)
    except subprocess.TimeoutExpired:
        fail("the comparison took more than 20 minutes")
    for line in done.stderr.decode("utf-8", "replace").splitlines():
        print("  |", report.shown(line), file=sys.stderr, flush=True)
    sys.stdout.write(done.stdout.decode("utf-8"))
    return 0 if done.returncode == 0 else 1


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--dump", type=Path, default=DUMP, help="the program sdf_record_dump")
    parser.add_argument("--root", type=Path, default=environment.ROOT, help="directory of the environment")
    parser.add_argument("--summary", type=Path, help="file a table in Markdown is added to")
    parser.add_argument("--expect", type=int, help="number of files there have to be")
    parser.add_argument("files", type=Path, nargs="*", metavar="FILE", help="all committed ones without it")
    args = parser.parse_args(argv)
    if not environment.supported(platform.system(), platform.machine()):
        fail("libsdformat runs here on Linux on x86-64 alone")
    args.root, args.dump = args.root.resolve(), args.dump.resolve()
    args.summary = args.summary and args.summary.resolve()
    args.files = [one.resolve() for one in args.files] or committed()
    if args.expect not in (None, len(args.files)):
        fail("{} files are expected, and {} were given", args.expect, len(args.files))
    if Path(sys.prefix).resolve() == args.root / "env":
        return inside(args) or 0
    return outside(args)


if __name__ == "__main__":
    sys.exit(main())
