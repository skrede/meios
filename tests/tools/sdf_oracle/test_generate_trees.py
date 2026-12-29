import re
import tempfile
import unittest
import xml.etree.ElementTree as xml
from pathlib import Path
from unittest import mock

import generate_trees
from tree_text import QUARTER

FILES = list(generate_trees.trees(generate_trees.COUNT, generate_trees.SEED))


class scratch(unittest.TestCase):
    def setUp(self):
        made = tempfile.TemporaryDirectory()
        self.addCleanup(made.cleanup)
        self.out = Path(made.name).resolve() / "trees"


class the_bytes(scratch):
    def test_the_digest_is_the_committed_one(self):
        self.assertEqual(len(FILES), 200)
        self.assertEqual(generate_trees.digest(FILES), generate_trees.DIGEST)

    def test_what_is_written_is_what_was_drawn(self):
        self.assertEqual(generate_trees.main(["--out", str(self.out)]), 0)
        self.assertEqual([(one.name, one.read_bytes()) for one in sorted(self.out.iterdir())], FILES)
        self.assertFalse(any(b"\r" in content for _, content in FILES))

    def test_another_digest_writes_nothing(self):
        with mock.patch.object(generate_trees, "DIGEST", "0" * 64), self.assertRaises(SystemExit) as stopped:
            generate_trees.main(["--out", str(self.out)])
        self.assertIn(generate_trees.digest(FILES), stopped.exception.code)
        self.assertFalse(self.out.exists())

    def test_a_directory_that_is_there_is_refused(self):
        self.out.mkdir()
        with self.assertRaises(SystemExit):
            generate_trees.main(["--count", "1", "--out", str(self.out)])
        self.assertEqual(list(self.out.iterdir()), [])

    def test_a_smaller_number_gives_the_first_ones_and_another_seed_others(self):
        self.assertEqual(list(generate_trees.trees(3, generate_trees.SEED)), FILES[:3])
        self.assertNotEqual(list(generate_trees.trees(1, generate_trees.SEED + 1)), FILES[:1])


class the_models(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.roots = [xml.fromstring(content) for _, content in FILES]

    def all(self, path):
        return [one for root in self.roots for one in root.iterfind(path)]

    def test_each_version_and_each_type_of_joint_occurs(self):
        versions = [one.get("version") for one in self.roots]
        self.assertEqual([versions.count(one) for one in ("1.8", "1.9", "1.10", "1.11", "1.12")], [40] * 5)
        kinds = [one.get("type") for one in self.all("model/joint")]
        for kind in ("fixed", "ball", "revolute", "continuous", "prismatic"):
            self.assertGreater(kinds.count(kind), 100, kind)

    def test_the_trees_have_two_to_thirty_links(self):
        sizes = {len(one.findall("model/link")) for one in self.roots}
        self.assertEqual((min(sizes), max(sizes)), (2, 30))

    # A joint holds one link, so the links without one are free.
    def test_there_are_free_roots_roots_at_the_world_and_both(self):
        found = []
        for root in self.roots:
            free = len(root.findall("model/link")) > len(root.findall("model/joint"))
            found.append((free, any(one.text == "world" for one in root.iterfind("model/joint/parent"))))
        for kind in ((True, False), (False, True), (True, True)):
            self.assertGreater(found.count(kind), 60, kind)
        self.assertNotIn((False, False), found)

    def test_poses_are_measured_and_written_in_every_way(self):
        named = {one.get("relative_to", "-").split("_")[0] for one in self.all("model//pose")}
        self.assertEqual(named, {"-", "", "link", "joint", "frame"})
        self.assertEqual({one.get("rotation_format") for one in self.all("model//pose")}, {None, "euler_rpy", "quat_xyzw"})
        self.assertEqual({one.get("degrees") for one in self.all("model//pose")}, {None, "true"})
        ends = {one.get("attached_to", "-").split("_")[0] for one in self.all("model/frame")}
        self.assertEqual(ends, {"-", "", "link", "joint", "frame"})

    def test_quaternions_have_unit_length(self):
        for one in self.all("model//pose[@rotation_format='quat_xyzw']"):
            turn = [float(each) for each in one.text.split()[3:]]
            self.assertAlmostEqual(sum(each * each for each in turn), 1.0, delta=1e-14)

    def test_one_tree_in_ten_has_a_pitch_near_a_quarter_turn(self):
        steep = 0
        for root in self.roots:
            pitches = [float(one.text.split()[4]) * (QUARTER / 90.0 if one.get("degrees") else 1.0)
                       for one in root.iterfind("model//pose") if one.get("rotation_format") != "quat_xyzw"]
            steep += any(abs(abs(one) - QUARTER) <= 1e-7 for one in pitches)
        self.assertEqual(steep, 20)

    def test_axes_limits_springs_and_mimics_occur(self):
        text = b"".join(content for _, content in FILES).decode("ascii")
        for part in ("<xyz>", 'expressed_in="__model__"', 'expressed_in="joint_', "<lower>-inf", "<upper>inf", "<effort>-1<",
                     "<velocity>inf", "<spring_stiffness>", "<mimic ", "canonical_link="):
            self.assertGreater(text.count(part), 20, part)
        for part in ("lower", "upper", "effort", "velocity"):
            self.assertTrue(re.search("<{}>-?[0-9]+[.]".format(part), text), part)
            self.assertGreater(text.count("<limit>"), text.count("<" + part + ">"), part)


if __name__ == "__main__":
    unittest.main()
