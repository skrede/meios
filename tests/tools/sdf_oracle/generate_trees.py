#!/usr/bin/env python3
"""Writes SDF models of links, joints and frames that are drawn from a seed, the same bytes on every system.

Only the sequence of Random.random() is promised to stay, and only sums, products, quotients and square roots are rounded
alike everywhere. So nothing else of random is used, and no function whose last digit a C library decides.
"""
import sys
import math
import random
import hashlib
import argparse
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from environment import fail
from tree_text import MODEL, element, writer

SEED = 1
COUNT = 200
DIGEST = "ee6977eaa7ce4e299a09a36ed0bef3b9aef2ccfc0b6da28582fafd8dc743c0cd"
WORLD = "world"
VERSIONS = ("1.8", "1.9", "1.10", "1.11", "1.12")
ROOTS = ((None,), (WORLD,), (WORLD, None))
TYPES = ("fixed", "ball", "revolute", "continuous", "prismatic")


class drawn:
    def __init__(self, seed):
        self.next = random.Random(seed).random

    def real(self, low, high):
        return low + (high - low) * self.next()

    def count(self, least, most):
        return least + int((most - least + 1) * self.next())

    def often(self, share):
        return self.next() < share

    def one(self, items):
        return items[self.count(0, len(items) - 1)]

    def mixed(self, items):
        left = list(items)
        return [left.pop(self.count(0, len(left) - 1)) for _ in items]

    def direction(self, size):
        while True:
            found = [self.real(-1.0, 1.0) for _ in range(size)]
            square = 0.0
            # Python's sum() rounds otherwise from version 3.12 on.
            for one in found:
                square += one * one
            length = math.sqrt(square)
            if length > 0.1:
                return [one / length for one in found]


class tree:
    """Which link hangs on which, what each joint and frame is attached to, and in which order poses may name frames."""

    def __init__(self, draw, roots):
        links = ["link_{}".format(at) for at in range(draw.count(2, 30))]
        held = self.hung(draw, draw.mixed(links), roots)
        self.joints = {"joint_{}".format(at): one for at, one in enumerate(held)}
        frames = ["frame_{}".format(at) for at in range(draw.count(0, len(links) // 2 + 2))]
        self.types = {name: draw.one(TYPES) for name in self.joints}
        self.order = draw.mixed([*links, *self.joints, *frames])
        self.ranks = draw.mixed(self.order)
        self.canonical = draw.one(links) if draw.often(0.3) else None
        first = next(one for one in self.order if one in links)
        self.bodies = dict([(MODEL, self.canonical or first), *zip(links, links)])
        self.ends = {}
        for name in draw.mixed([*self.joints, *frames]):
            self.attach(draw, name)

    @staticmethod
    def hung(draw, links, roots):
        held = []
        for at, link in enumerate(links):
            alone = at < len(roots) or draw.often(0.1)
            parent = (roots[at] if at < len(roots) else draw.one(roots)) if alone else draw.one(links[:at])
            if parent is not None:
                held.append((parent, link))
        return held

    # Each is attached to one that is there already, so that no attachments run in a circle.
    def attach(self, draw, name):
        if name not in self.joints:
            self.ends[name] = draw.one([None, *self.bodies])
            self.bodies[name] = self.bodies[self.ends[name] or MODEL]
            return
        parent, child = self.joints[name]
        on = {link: [one for one, body in self.bodies.items() if body == link] for link in (parent, child)}
        self.ends[name] = (WORLD if parent == WORLD else draw.one(on[parent]), draw.one(on[child]))
        self.bodies[name] = child

    # A pose is measured only in what ranks below it, so that no poses run in a circle.
    def below(self, name):
        return [MODEL, *self.ranks[:self.ranks.index(name)]]


def trees(count, seed):
    draw = drawn(seed)
    for at in range(count):
        name = "tree_{:03}".format(at)
        held = tree(draw, ROOTS[at % len(ROOTS)])
        # One in ten, and not always one of the same version.
        steep = at % 10 == at // 10 % 10
        text = writer(draw, held, steep).model(name)
        yield name + ".sdf", (element("sdf", "\n", text, "\n", version=VERSIONS[at % len(VERSIONS)]) + "\n").encode("ascii")


def digest(files):
    have = hashlib.sha256()
    for name, content in files:
        have.update(name.encode("ascii") + b"\n" + content)
    return have.hexdigest()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", type=Path, required=True, help="a directory that is not there yet")
    parser.add_argument("--count", type=int, help="{} without it".format(COUNT))
    parser.add_argument("--seed", type=int, help="{} without it".format(SEED))
    args = parser.parse_args(argv)
    files = list(trees(COUNT if args.count is None else args.count, SEED if args.seed is None else args.seed))
    if args.count is None and args.seed is None and digest(files) != DIGEST:
        fail("the generated trees have the digest {}, where {} is committed; nothing was written", digest(files), DIGEST)
    if args.out.exists():
        fail("{} is there already", args.out)
    args.out.mkdir(parents=True)
    for name, content in files:
        (args.out / name).write_bytes(content)
    return 0


if __name__ == "__main__":
    sys.exit(main())
