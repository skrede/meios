import re
import math
import unittest
from types import SimpleNamespace

import compare
import reference
from test_compare import UNPLACED, comparing, frame, line

QUARTER = 0.5 * math.pi
HINGE = (0, 0, 1, "-inf", "inf", "inf", "inf", 0, 0, 0, 0, *"---")
ENDS = {"near": ("base", "left"), "far": ("base", "right"), "lid": ("left", "top"), "catch": ("right", "top")}
# The place of each joint in the model as x, y and yaw. A link stands where the joint does that holds it.
JOINTS = {"near": (1, 0, QUARTER), "far": (3, 0, 0), "lid": (1, 2, 0), "catch": (3, 2, QUARTER)}
LINKS = {"base": (0, 0, 0), "left": JOINTS["near"], "right": JOINTS["far"], "top": JOINTS["lid"]}


def flat(x=0, y=0, yaw=0):
    return x, y, 0, 0, 0, yaw


CATCH = flat(0, 2, QUARTER)
LOOP = line("loop", "catch", "hinge", "right", "top", 0, 0, 1, *CATCH, *flat(2, 0, QUARTER))
DUMP = "".join((
    "accepted\n", *(line("link", one, "-") for one in LINKS),
    line("joint", "near", "revolute", *ENDS["near"], *flat(1, 0, QUARTER), *HINGE, "tree"),
    line("joint", "far", "revolute", *ENDS["far"], *flat(3), *HINGE, "tree"),
    line("joint", "lid", "revolute", *ENDS["lid"], *flat(2, 0, -QUARTER), *HINGE, "tree"),
    line("joint", "catch", "revolute", *ENDS["catch"], *CATCH, *HINGE, "loop"),
    frame("__model__", "model", "base"), *(frame(one, "link", one) for one in LINKS),
    *(frame(one, "joint", ENDS[one][1]) for one in ("near", "far", "lid")),
    frame("catch", "joint", "top", *flat(2, 0, QUARTER)), line("floating_root", "base", *UNPLACED), LOOP))


def cut_at(*names):
    text = DUMP.replace(LOOP, "").replace("\tloop\n", "\ttree\n")
    for name in names:
        parent, child = ENDS[name]
        text = re.sub("(joint\t{}\t.*)tree".format(name), r"\1loop", text)
        text += LOOP.replace("catch", name).replace("right\ttop", parent + "\t" + child)
    return text


def always(**held):
    return SimpleNamespace(**{name: lambda *_, one=one: one for name, one in held.items()})


def pose(x, y, yaw):
    turn = always(w=math.cos(0.5 * yaw), x=0.0, y=0.0, z=math.sin(0.5 * yaw))
    return always(rot=turn, pos=(float(x), float(y), 0.0))


def seen_from(origin, x, y, yaw):
    x, y, back = x - origin[0], y - origin[1], -origin[2]
    return pose(math.cos(back) * x - math.sin(back) * y, math.sin(back) * x + math.cos(back) * y, yaw + back)


def stands(name, place, **held):
    resolver = SimpleNamespace(resolve=lambda link: seen_from({"__model__": (0, 0, 0), **LINKS}[link], *place))
    return always(name=name, semantic_pose=resolver, **held)


# What reference.py asks of a model of libsdformat, for the mechanism above.
class library:
    def __init__(self, kind="REVOLUTE", ends=ENDS):
        mass = always(mass=1.0, diagonal_moments=(1.0,) * 3, off_diagonal_moments=(0.0,) * 3)
        inertial = always(mass_matrix=mass, pose=pose(0, 0, 0))
        axis = always(mimic=None, resolve_xyz=(0.0, 0.0, 1.0), lower=-math.inf, upper=math.inf, effort=math.inf,
                      max_velocity=math.inf, damping=0.0, friction=0.0, spring_stiffness=0.0, spring_reference=0.0)
        links = [stands(one, LINKS[one], inertial=inertial, visual_count=0, collision_count=0) for one in LINKS]
        joints = [stands(one, JOINTS[one], type=SimpleNamespace(name=kind if one == "catch" else "REVOLUTE"),
                         resolve_parent_link=ends[one][0], resolve_child_link=ends[one][1]) for one in JOINTS]
        for one in joints:
            one.axis = lambda at: None if at else axis
        self.link_by_index, self.joint_by_index = links.__getitem__, joints.__getitem__
        self.link_by_name = lambda name: links[list(LINKS).index(name)]
        self.link_count, self.joint_count, self.frame_count = lambda: len(links), lambda: len(joints), lambda: 0
        self.raw_pose = lambda: pose(0, 0, 0)
        self.canonical_link_and_relative_name = lambda: (None, "base")


class loops(comparing):
    def run_on(self, ours, theirs=library(), **_):
        def theirs_of(path, closing):
            return {"verdict": "accepted", **reference.quantities((None, theirs), closing)}
        return compare.compared([self.path], (), lambda path: compare.described(ours), theirs_of, self.out, self.summary)

    def found(self, ours, theirs=library()):
        return [one.quantity for one in self.run_on(ours, theirs)[0].open]

    def test_a_loop_agrees_in_each_quantity(self):
        one = self.run_on(DUMP)[0]
        self.assertEqual(one.open, [])
        self.assertEqual(set(filter(lambda name: name.startswith(("loop", "cut")), compare.described(DUMP))),
                         {"cut", *("loop catch " + each for each in ("kind", "parent", "child", "axis", "by parent position",
                                                                     "by parent rotation", "by child position", "by child rotation"))})

    def test_a_loop_that_is_off_is_named(self):
        for before, after, wanted in (("hinge", "slider", "kind"), ("\t1\t0\t2\t", "\t-1\t0\t2\t", "axis"),
                                      ("\t0\t2\t0\t", "\t0\t2.000001\t0\t", "by parent position"),
                                      ("\t2\t0\t0\t0\t0\t", "\t2.000001\t0\t0\t0\t0\t", "by child position"),
                                      ("\t0\t{}\n".format(QUARTER), "\t0\t1.5708\n", "by child rotation")):
            with self.subTest(wanted=wanted):
                self.assertEqual(LOOP.count(before), 1)
                self.assertEqual(self.found(DUMP.replace(LOOP, LOOP.replace(before, after))), ["loop catch " + wanted])

    def test_exchanged_ends_are_found(self):
        found = self.found(DUMP.replace(LOOP, LOOP.replace("right\ttop", "top\tright")))
        self.assertLessEqual({"loop catch parent", "loop catch child"}, set(found))
        self.assertTrue(all(one.startswith("loop catch ") for one in found))

    def test_each_type_of_joint_has_its_kind_of_loop(self):
        for kind, loop in (("CONTINUOUS", "hinge"), ("PRISMATIC", "slider"), ("FIXED", "fixed"), ("BALL", "ball")):
            with self.subTest(kind=kind):
                axis = LOOP if loop in ("hinge", "slider") else LOOP.replace("\t1\t0\t2\t", "\t0\t0\t2\t")
                found = self.found(DUMP.replace(LOOP, axis.replace("hinge", loop)), library(kind))
                self.assertEqual([one for one in found if one.startswith("loop")], [])

    def test_a_wrong_cut_is_one_difference(self):
        for names, why in (((), "two parents"), (("near",), "two parents"), (("lid", "catch"), "two trees"),
                           (("near", "catch"), "two trees")):
            with self.subTest(names=names):
                self.assertEqual(self.found(cut_at(*names)), ["cut"])
                self.assertIn(why, self.out.getvalue())

    def test_a_ring_that_is_left_is_one_difference(self):
        ring = {**ENDS, "far": ("top", "right"), "catch": ("right", "base")}
        have = cut_at().replace("base\tright", "top\tright").replace("right\ttop", "right\tbase")
        have = have.replace("frame\tcatch\tjoint\ttop", "frame\tcatch\tjoint\tbase")
        self.assertEqual(self.found(have, library(ends=ring)), ["cut"])
        self.assertIn("a ring", self.out.getvalue())

    def test_a_dump_whose_loops_and_joints_do_not_match_ends_the_run(self):
        for text, wanted in ((DUMP.replace(LOOP, ""), "catch"), (DUMP.replace("\tloop\n", "\ttree\n"), "catch"),
                             (DUMP + LOOP, "catch"), (DUMP.replace("\tloop\n", "\tmaybe\n"), "cannot be read"),
                             (DUMP[:-20] + "\n", "cannot be read"), (DUMP.replace("catch", "nobody"), "nobody")):
            with self.subTest(text=text[-60:]):
                self.assertIn(wanted, self.refused(text))

    def test_the_committed_documents_with_loops_are_among_them(self):
        found = {one.name for one in compare.committed()}
        self.assertLessEqual({"four_bar.sdf", "loops_of_every_kind.sdf", "joint_loop.sdf", "joint_loop_ring.sdf"}, found)


if __name__ == "__main__":
    unittest.main()
