import io
import hashlib
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import public_models

BYTES = b"<sdf>\r\n</sdf>\n"
DIGEST = hashlib.sha256(BYTES).hexdigest()
COMMIT = "0123456789" * 4
FIELDS = ("owner/models", COMMIT, "models/arm/model.sdf", DIGEST, "Apache-2.0")
LINE = "\t".join(FIELDS)


class refusing(unittest.TestCase):
    def refusal(self, call, *arguments):
        with self.assertRaises(SystemExit) as refused:
            call(*arguments)
        self.assertTrue(refused.exception.code.startswith("sdf oracle: "), refused.exception.code)
        return refused.exception.code


class the_list(refusing):
    def test_the_committed_one_names_eight_files(self):
        text = public_models.LIST.read_bytes().decode("ascii").replace("\r\n", "\n")
        entries = public_models.listed(text)
        self.assertEqual(entries, public_models.listed(text.replace("\n", "\r\n")))
        self.assertEqual(len(entries), 8)
        self.assertEqual({one.license for one in entries}, {"BSD-3-Clause", "Apache-2.0"})

    def test_a_line_that_pins_nothing_is_refused(self):
        for at, wrong in ((0, "models"), (0, "../models"), (0, "owner/.."), (1, "main"), (1, COMMIT[:-1]), (1, "refs/heads/main"),
                          (2, "../model.sdf"), (2, "models/../model.sdf"), (2, "/models/model.sdf"), (2, "models//model.sdf"),
                          (2, "models/model.sdf?raw"), (2, "models\\model.sdf"), (2, "models/model.xml"), (3, DIGEST[:-1]),
                          (3, DIGEST.upper() + "0"), (3, ""), (4, "")):
            line = "\t".join((*FIELDS[:at], wrong, *FIELDS[at + 1:]))
            with self.subTest(line=line):
                self.assertIn(repr(line), self.refusal(public_models.listed, LINE + "\n" + line + "\n"))
        self.refusal(public_models.listed, LINE + "\tmore\n")
        self.refusal(public_models.listed, LINE.rsplit("\t", 1)[0] + "\n")

    def test_an_empty_list_and_a_file_named_twice_are_refused(self):
        self.refusal(public_models.listed, "# a comment\n")
        self.refusal(public_models.listed, LINE + "\n" + LINE + "\n")

    def test_the_address_and_the_place(self):
        one = public_models.listed(LINE)[0]
        self.assertEqual(one.url(), "https://raw.githubusercontent.com/owner/models/" + COMMIT + "/models/arm/model.sdf")
        self.assertEqual(one.place(Path("out")).as_posix(), "out/owner/models/models/arm/model/model.sdf")


class a_file(refusing):
    def setUp(self):
        made = tempfile.TemporaryDirectory()
        self.addCleanup(made.cleanup)
        self.root = Path(made.name).resolve()
        self.place = self.root / "one" / "model.sdf"

    def files(self):
        return [one for one in self.root.rglob("*") if one.is_file()]

    def test_the_right_one_stands_alone_in_a_new_directory(self):
        self.assertEqual(public_models.received(io.BytesIO(BYTES), len(BYTES), DIGEST, self.place), self.place)
        self.assertEqual(self.place.read_bytes(), BYTES)
        self.assertEqual(self.files(), [self.place])
        self.assertIn("is there already", self.refusal(public_models.received, io.BytesIO(BYTES), 99, DIGEST, self.place))
        self.assertEqual(self.place.read_bytes(), BYTES)

    def test_a_larger_one_leaves_nothing(self):
        self.assertIn("larger than", self.refusal(public_models.received, io.BytesIO(BYTES), len(BYTES) - 1, DIGEST, self.place))
        self.assertEqual(self.files(), [])

    def test_one_with_another_hash_leaves_nothing(self):
        self.assertIn(DIGEST, self.refusal(public_models.received, io.BytesIO(BYTES + b" "), 99, DIGEST, self.place))
        self.assertEqual(self.files(), [])

    def test_a_wrong_file_ends_the_run_before_the_next(self):
        listing = self.root / "list.tsv"
        listing.write_bytes((LINE + "\n" + LINE.replace("arm", "leg") + "\n").encode("ascii"))
        with mock.patch.object(public_models.urllib.request, "urlopen", return_value=io.BytesIO(b"<other/>")) as opened:
            self.refusal(public_models.main, ["--list", str(listing), "--out", str(self.root / "out")])
        opened.assert_called_once()
        self.assertEqual(self.files(), [listing])


if __name__ == "__main__":
    unittest.main()
