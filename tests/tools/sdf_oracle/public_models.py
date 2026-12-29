#!/usr/bin/env python3
"""Fetches the SDF models of other projects that public_models.tsv names, each held to its sha256 before anything reads it."""
import io
import re
import sys
import argparse
import urllib.request
from pathlib import Path, PurePosixPath
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from environment import fail, stored

LIST = HERE / "public_models.tsv"
LIMIT = 5_000_000
PART = r"[0-9A-Za-z_][0-9A-Za-z_.-]*"
FIELDS = (PART + "/" + PART, "[0-9a-f]{40}", "(?:" + PART + r"/)*" + PART + r"\.sdf", "[0-9a-f]{64}", PART)


class entry(NamedTuple):
    repository: str
    commit: str
    path: str
    digest: str
    license: str

    def url(self):
        return "https://raw.githubusercontent.com/{}/{}/{}".format(*self[:3])

    # Two files of one directory get a directory each.
    def place(self, out):
        path = PurePosixPath(self.path)
        return out.joinpath(self.repository, path.with_suffix(""), path.name)


def listed(text):
    entries = []
    for line in text.splitlines():
        if line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != len(FIELDS) or not all(re.fullmatch(*pair) for pair in zip(FIELDS, fields)):
            fail("the list of public models holds {!r}, which is no file at a commit with its sha256 and license", line)
        entries.append(entry(*fields))
    if not entries or len({one.place(HERE) for one in entries}) != len(entries):
        fail("the list of public models is empty or names a file twice")
    return entries


def received(stream, limit, digest, place):
    content = stream.read(limit + 1)
    if len(content) > limit:
        fail("{} is larger than {} bytes", place.name, limit)
    try:
        place.parent.mkdir(parents=True)
    except FileExistsError:
        fail("{} is there already, and each file goes into a new directory", place.parent)
    return stored(io.BytesIO(content), digest, place)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", type=Path, required=True, help="directory each file gets a new directory in")
    parser.add_argument("--list", type=Path, default=LIST, help="the committed one without it")
    args = parser.parse_args(argv)
    for one in listed(args.list.read_text(encoding="ascii")):
        try:
            with urllib.request.urlopen(one.url(), timeout=60) as stream:
                print(received(stream, LIMIT, one.digest, one.place(args.out.resolve())))
        except OSError as error:
            fail("{} could not be fetched: {}", one.url(), error)
    return 0


if __name__ == "__main__":
    sys.exit(main())
