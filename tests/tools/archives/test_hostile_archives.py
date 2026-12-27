import zlib
import tempfile
import unittest
from pathlib import Path

import hostile_archives

TESTS = Path(__file__).resolve().parents[2]
COMMITTED = {"--out": TESTS / "fixtures" / "zip", "--seeds": TESTS / "fuzz" / "corpus" / "zip_source"}
# Also the least a libFuzzer run takes for its longest input, so a longer seed would slow the whole run down.
MOST_BYTES = 4096


def archives_below(root):
    return {path.relative_to(root).as_posix(): path.read_bytes() for path in root.rglob("*.zip")}


class committed_archives(unittest.TestCase):
    def test_a_fresh_run_writes_the_committed_archives_and_no_other(self):
        for option, folder in COMMITTED.items():
            with self.subTest(option), tempfile.TemporaryDirectory() as scratch:
                hostile_archives.main([option, scratch])
                written = archives_below(Path(scratch))
                committed = archives_below(folder)
                self.assertTrue(written)
                self.assertEqual(sorted(written), sorted(committed))
                for name, data in written.items():
                    self.assertTrue(data == committed[name], name + " differs from the committed archive")

    def test_every_archive_is_small(self):
        for folder in COMMITTED.values():
            for name, data in archives_below(folder).items():
                self.assertLessEqual(len(data), MOST_BYTES, name)

    def test_each_literal_deflate_stream_holds_the_text_it_stands_for(self):
        manifest = hostile_archives.MANIFEST
        for text, stream in ((hostile_archives.GRAIN, hostile_archives.GRAIN_DEFLATED),
                             (hostile_archives.LONG, hostile_archives.LONG_DEFLATED),
                             (hostile_archives.URDF, hostile_archives.URDF_DEFLATED),
                             (manifest % b"arm", hostile_archives.ARM_MANIFEST_DEFLATED),
                             (manifest % b"hand", hostile_archives.HAND_MANIFEST_DEFLATED)):
            self.assertEqual(zlib.decompress(stream, -15), text)


if __name__ == "__main__":
    unittest.main()
