import zlib
import tempfile
import unittest
from pathlib import Path

import hostile_archives

COMMITTED = Path(__file__).resolve().parents[2] / "fixtures" / "zip"
MOST_BYTES = 4096


def archives_below(root):
    return {path.relative_to(root).as_posix(): path.read_bytes() for path in root.rglob("*.zip")}


class committed_archives(unittest.TestCase):
    def test_a_fresh_run_writes_the_committed_archives_and_no_other(self):
        with tempfile.TemporaryDirectory() as scratch:
            hostile_archives.main(["--out", scratch])
            written = archives_below(Path(scratch))
        committed = archives_below(COMMITTED)
        self.assertEqual(sorted(written), sorted(committed))
        for name, data in written.items():
            self.assertTrue(data == committed[name], name + " differs from the committed archive")

    def test_every_archive_is_small(self):
        for name, data in archives_below(COMMITTED).items():
            self.assertLessEqual(len(data), MOST_BYTES, name)

    def test_each_literal_deflate_stream_holds_the_text_it_stands_for(self):
        self.assertEqual(zlib.decompress(hostile_archives.GRAIN_DEFLATED, -15), hostile_archives.GRAIN)
        self.assertEqual(zlib.decompress(hostile_archives.LONG_DEFLATED, -15), hostile_archives.LONG)


if __name__ == "__main__":
    unittest.main()
