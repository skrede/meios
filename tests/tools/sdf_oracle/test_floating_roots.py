import unittest

import compare
from test_compare import DUMP, comparing, line

BASE = ["floating root base position", "floating root base rotation"]
ARM = ["floating root arm position", "floating root arm rotation"]
ROOT = line("floating_root", "base", 0, 0, 0.5, 0, 0, 0.1)


class floating_roots(comparing):
    def test_equal_roots_agree_and_are_counted(self):
        without = self.run_on(DUMP)[0]
        one = self.run_on(DUMP + ROOT, DUMP + ROOT)[0]
        self.assertEqual((one.open, one.count), ([], without.count + 2))

    def test_a_root_in_another_place_is_found(self):
        for before, after, quantity in (("0.5\t", "0.500001\t", BASE[0]), ("0.1\n", "0.100001\n", BASE[1])):
            with self.subTest(quantity=quantity):
                self.assertEqual(self.found(DUMP + ROOT.replace(before, after), DUMP + ROOT), [quantity])

    def test_a_root_too_few_is_named(self):
        self.assertEqual(self.found(DUMP, DUMP + ROOT), BASE)

    def test_a_root_too_many_is_named(self):
        self.assertEqual(self.found(DUMP + ROOT + ROOT.replace("base", "arm"), DUMP + ROOT), ARM)

    def test_a_broken_line_ends_the_run(self):
        for lines, wanted in ((ROOT.replace("\t0.1", ""), "cannot be read"),
                              (ROOT.replace("0.5", "a half"), "cannot be read"),
                              (ROOT.replace("base", "nobody"), "nobody"),
                              (ROOT + ROOT, "twice")):
            with self.subTest(lines=lines):
                self.assertIn(wanted, self.refused(DUMP + lines))


class committed_documents(unittest.TestCase):
    def test_those_with_free_links_are_among_them(self):
        found = {one.relative_to(compare.REPO).as_posix() for one in compare.committed()}
        for wanted in ("bb8/model.sdf", "profile/free_link_in_placed_model.sdf", "profile/free_link_too_far.sdf"):
            with self.subTest(wanted=wanted):
                self.assertIn("tests/fixtures/sdf/" + wanted, found)


if __name__ == "__main__":
    unittest.main()
