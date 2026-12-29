import io
import json
import hashlib
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import environment

CHANNEL = "https://conda.anaconda.org/conda-forge/"
DIGEST = "0123456789abcdef" * 4
LINE = CHANNEL + "noarch/one-1.0-h1_0.conda#sha256:" + DIGEST
LOCK = "# a comment\n@EXPLICIT\n" + LINE + "\n" + CHANNEL + "linux-64/two-2.0-0.tar.bz2#sha256:" + DIGEST + "\n"
BYTES = b"an archive\r\nwith both\nline ends"


class refusing(unittest.TestCase):
    def refusal(self, call, *arguments):
        with self.assertRaises(SystemExit) as refused:
            call(*arguments)
        message = str(refused.exception)
        self.assertTrue(message.startswith("sdf oracle: "), message)
        return message

    def scratch(self):
        made = tempfile.TemporaryDirectory()
        self.addCleanup(made.cleanup)
        return Path(made.name).resolve()


class the_lock(refusing):
    def test_the_committed_one_is_taken_whole(self):
        text = environment.LOCK.read_bytes().decode("ascii")
        taken = environment.entries(text)
        self.assertEqual(len(taken), text.count("https://"))
        self.assertEqual(taken, sorted(set(taken)))
        for name, version, build, digest in environment.PINS:
            self.assertIn("{}linux-64/{}-{}-{}.conda#sha256:{}".format(CHANNEL, name, version, build, digest), taken)
        self.assertFalse([line for line in taken if "/sdformat-" in line and "/sdformat-python-" not in line])

    def test_line_ends_make_no_difference(self):
        unix, windows = environment.entries(LOCK), environment.entries(LOCK.replace("\n", "\r\n"))
        self.assertEqual(len(unix), 2)
        self.assertEqual(unix, windows)
        self.assertEqual(environment.stamped(unix), environment.stamped(windows))

    def test_another_lock_has_another_stamp(self):
        other = environment.entries(LOCK.replace("one-1.0", "one-1.1"))
        self.assertNotEqual(environment.stamped(environment.entries(LOCK)), environment.stamped(other))

    def test_a_line_that_pins_nothing_is_refused(self):
        for line in (LINE.split("#")[0], LINE[:-1], LINE + "0", LINE.replace("https:", "http:"),
                     LINE.replace("conda.anaconda.org", "conda.example.org"), LINE.replace("conda-forge", "defaults"),
                     LINE.replace("noarch", "osx-64"), LINE.replace("one-1.0", "../one-1.0"), "one=1.0", "", " " + LINE):
            with self.subTest(line=line):
                self.assertIn(repr(line), self.refusal(environment.entries, "@EXPLICIT\n" + line + "\n"))

    def test_a_lock_without_its_mark_is_refused(self):
        self.assertIn("@EXPLICIT", self.refusal(environment.entries, LINE + "\n"))
        self.assertIn("before @EXPLICIT", self.refusal(environment.entries, LINE + "\n" + LOCK))


class an_archive(refusing):
    def setUp(self):
        self.place = self.scratch() / "one.conda"

    def test_the_right_digest_puts_it_in_place(self):
        for older in (False, True):
            with self.subTest(older=older):
                if older:
                    self.place.write_bytes(b"older")
                environment.stored(io.BytesIO(BYTES), hashlib.sha256(BYTES).hexdigest(), self.place)
                self.assertEqual(self.place.read_bytes(), BYTES)
                self.assertEqual(list(self.place.parent.iterdir()), [self.place])

    def test_a_wrong_digest_leaves_nothing(self):
        for older in (False, True):
            with self.subTest(older=older):
                if older:
                    self.place.write_bytes(b"older")
                message = self.refusal(environment.stored, io.BytesIO(BYTES), DIGEST, self.place)
                self.assertIn(DIGEST, message)
                self.assertIn(hashlib.sha256(BYTES).hexdigest(), message)
                self.assertEqual(list(self.place.parent.iterdir()), [])


class what_is_installed(refusing):
    def records(self, **changed):
        meta = self.scratch()
        for name, version, build, digest in environment.PINS:
            record = {"name": name, "version": version, "build": build, "sha256": digest, "files": []}
            if name == "sdformat-python":
                record.update(changed)
            (meta / "{}.json".format(name)).write_text(json.dumps(record), encoding="utf-8")
        return meta

    def test_the_pinned_packages_are_taken(self):
        self.assertEqual(set(environment.recorded(self.records())), {"libsdformat", "sdformat-python"})

    def test_any_other_package_is_refused(self):
        for changed in ({"version": "16.1.1"}, {"build": "py312h46dfc19_4"}, {"sha256": DIGEST}, {"name": "sdformat"}):
            with self.subTest(changed=changed):
                self.assertIn("sdformat-python", self.refusal(environment.recorded, self.records(**changed)))
        self.assertIn("libsdformat", self.refusal(environment.recorded, self.scratch()))

    def test_the_module_is_a_file_of_the_package(self):
        prefix = self.scratch() / "env"
        module = prefix / "lib" / "sdformat.so"
        files = ["lib/sdformat.so"]
        environment.installed(module, prefix, files)
        environment.installed(prefix / "lib" / ".." / "lib" / "sdformat.so", prefix, files)
        for origin in (prefix.parent / "sdformat.so", prefix.parent / "env-other" / "lib" / "sdformat.so",
                       prefix / ".." / "lib" / "sdformat.so", prefix / "lib" / "sdformat" / "__init__.py"):
            with self.subTest(origin=origin):
                self.refusal(environment.installed, origin, prefix, files)


class the_system(refusing):
    def test_only_one_is_supported(self):
        self.assertTrue(environment.supported("Linux", "x86_64"))
        for system, machine in (("Linux", "aarch64"), ("Darwin", "x86_64"), ("Darwin", "arm64"), ("Windows", "AMD64")):
            with self.subTest(system=system, machine=machine):
                self.assertFalse(environment.supported(system, machine))

    def test_the_run_ends_there_before_anything_is_fetched(self):
        root = self.scratch() / "root"
        with mock.patch.object(environment.platform, "system", return_value="Darwin"), \
                mock.patch.object(environment, "fetched") as fetched:
            for wanted in ([], ["--prove"], ["--solve"]):
                self.assertIn("Linux", self.refusal(environment.main, ["--root", str(root), *wanted]))
        fetched.assert_not_called()
        self.assertFalse(root.exists())


if __name__ == "__main__":
    unittest.main()
