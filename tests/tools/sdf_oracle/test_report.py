import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import compare
import environment
import report
from test_compare import DUMP, comparing

REFUSED = "refused\tmissing_axis\n"


class refusals(comparing):
    def test_a_document_that_both_refuse_was_not_compared(self):
        self.assertIn("both refuse", self.refused(REFUSED, "refused\tother\n"))

    def test_a_document_of_the_profile_may_be_refused_by_both(self):
        with mock.patch.object(compare, "PROFILE", self.path.parent):
            self.assertEqual(self.found(REFUSED, "refused\tother\n"), [])

    def test_a_known_refusal_covers_no_other_one(self):
        entry = report.known(self.path, "verdict missing_axis", "a reason", "a source")
        self.assertEqual(self.run_on(REFUSED, entries=[entry])[0].open, [])
        one = self.run_on("refused\tunknown_frame\n", entries=[entry])[0]
        self.assertEqual([each.quantity for each in one.open], ["verdict unknown_frame"])
        self.assertEqual(one.stale, [entry])

    def test_a_run_without_an_accepted_document_reports_and_fails(self):
        args = mock.Mock(files=[self.path], summary=self.path.with_name("summary.md"))
        theirs = {"verdict": "accepted"}
        for text, status in ((REFUSED, "nothing but verdicts"), (DUMP, None)):
            ours = compare.described(text)
            with self.subTest(text=text[:8]), mock.patch.object(compare, "dumped", return_value=ours), \
                    mock.patch.object(compare, "resolved", return_value=ours if status is None else theirs), \
                    mock.patch.object(sys, "stdout", io.StringIO()):
                if status is None:
                    compare.inside(args)
                    continue
                with self.assertRaisesRegex(SystemExit, status):
                    compare.inside(args)
                self.assertIn("missing", args.summary.read_text(encoding="utf-8"))


class sizes(comparing):
    def test_a_summary_of_many_differences_keeps_its_totals_and_its_size(self):
        many = [report.difference("joint {} position".format(at), "(1.0)" * 9, "(2.0)" * 9, "far") for at in range(20000)]
        settled = [report.known(self.path, one.quantity, "a reason" * 9, "a source") for one in many]
        report.written([report.result(self.path, 20000, many, settled, [])], [], self.out, self.summary)
        text = self.summary.getvalue()
        self.assertLess(len(text.encode("utf-8")), 1 << 20)
        self.assertIn("20000 open differences", text[:200])
        self.assertEqual(text.count("more are left out here"), 2)
        self.assertEqual(self.out.getvalue().count("::warning"), 20000)

    def test_a_small_summary_leaves_nothing_out(self):
        self.run_on(DUMP.replace("\t0.25\t", "\t0.5\t"))
        self.assertIn("joint rail offset", self.summary.getvalue())
        self.assertNotIn("left out", self.summary.getvalue())


class lines(unittest.TestCase):
    # https://github.com/actions/runner/blob/main/src/Runner.Common/ActionCommand.cs
    def test_the_older_form_of_a_command_is_taken_apart(self):
        self.assertEqual(report.shown("a ##[error]b"), r"a ##\x5berror]b")

    def test_a_kept_download_is_hashed_and_not_fetched_again(self):
        with tempfile.TemporaryDirectory() as made:
            place = Path(made) / "kept"
            place.write_bytes(b"abc")
            digest = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
            with mock.patch.object(environment.urllib.request, "urlopen", side_effect=OSError("asked")):
                self.assertEqual(environment.fetched("https://example.invalid/kept", digest, place), place)
                with self.assertRaises(SystemExit):
                    environment.fetched("https://example.invalid/kept", "0" * 64, place)


if __name__ == "__main__":
    unittest.main()
