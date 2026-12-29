import io
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import compare
import environment
import report

UNPLACED = ["0"] * 6
UNLIMITED = ["-inf", "inf", "inf", "inf"]


def line(*fields):
    return "\t".join(map(str, fields)) + "\n"


def frame(name, kind, body, *place):
    return line("frame", name, kind, body, *(place or UNPLACED))


# Two links in one place on a third, so that a parent can change without a place.
DUMP = "".join((
    "accepted\n", line("link", "base", "-"), line("link", "slide", "-"), line("link", "arm", "body"),
    line("visual", "arm", 0, 0.5, 0, 0, 0.1, 0.2, 0.3), line("inertial", "arm", 0, *UNPLACED),
    line("joint", "rail", "prismatic", "base", "slide", *UNPLACED, 1, 0, 0, *UNLIMITED, *"----", "elbow", 2, 0.25),
    line("joint", "elbow", "revolute", "base", "arm", 0, 0, 1, 0, 0, 0, 0, 1, 0, -1.5, 1.5, 20, 2, 0.5, 0, 0, 0, *"---"),
    frame("__model__", "model", "base"), frame("base", "link", "base"), frame("slide", "link", "slide"),
    frame("arm", "link", "arm"), frame("rail", "joint", "slide"), frame("elbow", "joint", "arm"),
    frame("tip", "explicit_frame", "arm", 0, 0, 3, 1.5, 0, 0)))


class comparing(unittest.TestCase):
    def setUp(self):
        made = tempfile.TemporaryDirectory()
        self.addCleanup(made.cleanup)
        self.path = Path(made.name).resolve() / "one.sdf"
        self.path.write_bytes(b"<sdf/>\n")
        self.out, self.summary = io.StringIO(), io.StringIO()

    def run_on(self, ours, theirs=DUMP, entries=(), files=None):
        def theirs_of(path, whole):
            return compare.described(theirs)
        files = [self.path] if files is None else files
        return compare.compared(files, entries, lambda path: compare.described(ours), theirs_of, self.out, self.summary)

    def found(self, ours, theirs=DUMP):
        return [one.quantity for one in self.run_on(ours, theirs)[0].open]

    def refused(self, *arguments, **options):
        with self.assertRaises(SystemExit) as stopped:
            self.run_on(*arguments, **options)
        self.assertIsInstance(stopped.exception.code, str)
        self.assertEqual(self.summary.getvalue(), "")
        return stopped.exception.code


class quantities(comparing):
    def test_equal_dumps_agree(self):
        one = self.run_on(DUMP)[0]
        self.assertEqual((one.open, one.known, one.stale), ([], [], []))
        self.assertGreater(one.count, 60)
        self.assertNotIn("::warning", self.out.getvalue())

    def test_one_changed_number_gives_one_difference(self):
        for before, after, quantity in (
                ("arm\t0\t0.5\t", "arm\t0\t0.500001\t", "visual arm 0 position"),
                ("\t0.3\n", "\t0.300001\n", "visual arm 0 rotation"),
                ("slide\t0\t0\t0\t0\t0\t0\t1", "slide\t0\t0\t0\t0\t0\t0\t-1", "joint rail axis"),
                ("\t1\t0\t-1.5", "\t1\t0.000001\t-1.5", "joint elbow axis"),
                ("\t-1.5\t1.5\t", "\t-1.5\t1.500001\t", "joint elbow upper"),
                ("\t-inf\tinf\t", "\t-inf\t1e308\t", "joint rail upper"),
                ("\t0.25\n", "\t0.250001\n", "joint rail offset"),
                ("\t0\t3\t1.5\t", "\t0\t3.000001\t1.5\t", "frame tip position"),
                ("revolute", "continuous", "joint elbow type")):
            with self.subTest(quantity=quantity):
                self.assertEqual(DUMP.count(before), 1)
                self.assertEqual(self.found(DUMP.replace(before, after)), [quantity])

    def test_another_parent_in_the_same_place_is_found(self):
        self.assertEqual(self.found(DUMP.replace("revolute\tbase", "revolute\tslide")), ["joint elbow parent"])

    def test_a_missing_frame_is_named(self):
        have = "".join(one for one in DUMP.splitlines(True) if not one.startswith("frame\ttip"))
        self.assertEqual({one.rsplit(" ", 1)[0] for one in self.found(have)}, {"frame tip"})

    def test_a_missing_inertial_is_named(self):
        have = DUMP.replace("arm\tbody", "arm\t-").replace(line("inertial", "arm", 0, *UNPLACED), "")
        self.assertEqual(self.found(have), ["inertial arm written"])

    def test_a_fault_moves_what_hangs_from_the_joint(self):
        found = self.found(DUMP.replace("arm\t0\t0\t1\t", "arm\t0\t0\t1.000001\t"))
        self.assertIn("joint elbow position", found)
        self.assertIn("visual arm 0 position", found)
        self.assertNotIn("joint rail position", found)

    def test_one_side_that_refuses_is_one_difference(self):
        self.assertEqual(self.found("refused\tmissing_axis\n"), ["verdict"])
        self.assertIn("refused: missing_axis", self.out.getvalue())
        self.assertEqual(self.found(DUMP, "refused\tother\n"), ["verdict"])
        self.assertEqual(self.found("refused\tmissing_axis\n", "refused\tother\n"), [])


class whole_runs(comparing):
    def test_nothing_to_compare_fails(self):
        self.assertIn("0 files", self.refused(DUMP, files=[]))

    def test_a_vanished_file_fails(self):
        self.assertIn("is no file", self.refused(DUMP, files=[self.path, self.path.with_name("gone.sdf")]))

    def test_another_number_of_files_than_expected_fails(self):
        with mock.patch.object(compare.environment, "supported", return_value=True), \
                mock.patch.object(compare, "outside", return_value=0) as outside:
            self.assertEqual(compare.main(["--expect", "1", str(self.path)]), 0)
            with self.assertRaises(SystemExit) as stopped:
                compare.main(["--expect", "2", str(self.path)])
        self.assertEqual(stopped.exception.code, "sdf oracle: 2 files are expected, and 1 were given")
        outside.assert_called_once()

    def test_a_dump_that_is_not_whole_fails(self):
        for text in ("", "accepted\n", "accepted", DUMP[:-1], DUMP[:-20] + "\n", DUMP + "\n", DUMP + "wheel\ta\n",
                     "refused\n", DUMP.replace("\t0.25\n", "\t0.25\t1\n"), DUMP.replace("0.25", "a quarter"),
                     DUMP.replace("accepted", "maybe"), DUMP.replace("revolute\tbase", "revolute\tnobody"),
                     DUMP.replace("revolute\tbase", "revolute\tarm")):
            with self.subTest(text=text[-40:]):
                self.refused(text)

    def test_line_ends_make_no_difference(self):
        self.assertEqual(self.found(DUMP.replace("\n", "\r\n")), [])

    def test_the_committed_documents_are_all_there(self):
        found = compare.committed()
        self.assertGreaterEqual(len(found), 70)
        self.assertEqual(len(set(found)), len(found))
        self.assertIn(environment.CASE, found)


class known_differences(comparing):
    def entry(self, quantity, path=None):
        return report.known(path or self.path, quantity, "a reason", "a source")

    def test_an_entry_takes_away_its_own_difference_alone(self):
        ours = DUMP.replace("\t1.5\t20\t2\t", "\t1.6\t30\t2\t")
        one = self.run_on(ours, entries=[self.entry("joint elbow upper")])[0]
        self.assertEqual([each.quantity for each in one.open], ["joint elbow effort"])
        self.assertEqual([each.quantity for each in one.known], ["joint elbow upper"])
        self.assertEqual(self.out.getvalue().count("::warning"), 1)
        self.assertIn("a reason", self.summary.getvalue())

    def test_an_entry_that_matches_nothing_is_reported(self):
        gone, other = self.path.with_name("gone.sdf"), self.path.with_name("other.sdf")
        other.write_bytes(b"")
        entries = [self.entry("joint elbow upper"), self.entry("verdict", gone), self.entry("verdict", other)]
        self.run_on(DUMP, entries=entries)
        warned = [one for one in self.out.getvalue().splitlines() if one.startswith("::warning")]
        self.assertEqual(len(warned), 2)
        self.assertTrue(all("no longer applies" in one for one in warned))

    def test_the_list_reads_alike_with_either_line_end(self):
        text = compare.KNOWN.read_bytes().decode("utf-8").replace("\r\n", "\n")
        entries = compare.listed(text)
        self.assertEqual(entries, compare.listed(text.replace("\n", "\r\n")))
        self.assertTrue(entries and not any(map(compare.gone, entries)))
        self.assertEqual(len({one[:2] for one in entries}), len(entries))

    def test_an_entry_names_the_end_of_a_path(self):
        entry = compare.listed("models/a/model.sdf\tverdict\ta reason\ta source\n")[0]
        for path, wanted in (("out/models/a/model.sdf", True), ("models/a/model.sdf", True),
                             ("out/models/b/model.sdf", False), ("out/mymodels/a/model.sdf", False), ("model.sdf", False)):
            with self.subTest(path=path):
                self.assertEqual(compare.concerns(entry, Path(path)), wanted)
        self.assertTrue(compare.gone(entry))

    def test_an_entry_without_a_reason_is_refused(self):
        for text in ("a.sdf\tverdict\n", "a.sdf\tverdict\t\ta source\n", "a.sdf\tverdict\treason\tsource\tmore\n"):
            with self.subTest(text=text), self.assertRaises(SystemExit):
                compare.listed(text)


class names_of_a_document(comparing):
    # The name is "x", a line feed, "::error::y|<b>", a line separator and "%0Az".
    def test_a_name_adds_no_line_no_command_and_no_markup(self):
        name = "x%0A::error::y|<b>%E2%80%A8%250Az"
        ours = DUMP.replace("tip", name)
        self.assertEqual(len(self.found(ours)), 8)
        log, table = self.out.getvalue(), self.summary.getvalue()
        self.assertEqual(len(log.splitlines()), 10)
        self.assertFalse(re.search(r"^\s*::(?!warning file=)", log, re.M))
        self.assertIn(r"frame x\n::error::y|<b>\u2028%250Az position", log)
        rows = [one for one in table.splitlines() if "error" in one]
        self.assertEqual([one.count("|") for one in rows], [6] * 4)
        self.assertFalse(re.search(r"[<>]", "".join(rows)))


if __name__ == "__main__":
    unittest.main()
