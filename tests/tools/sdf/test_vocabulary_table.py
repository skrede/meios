import io
import tempfile
import unittest
import contextlib
from pathlib import Path
from unittest import mock

import vocabulary_table

ROOT = """<element name="sdf" required="1">
  <description>An example: <color_start>1 0 0 1</color_start></description>
  <attribute name="version" type="string" default="1.12" required="1"/>
  <include filename="body.sdf" required="*"/>
  <element name="note" type="string" default="a &quot;b&quot; \\ c" required="0"/>
</element>
"""
BODY = """<element name="part" required="0">
  <attribute name="fixed" type="bool" default="false" required="*"/>
  <element name="mass" type="double" default="1.0" required="1"/>
  <element name="part" ref="part" required="+"/>
  <include filename="addon.sdf" required="-1"/>
</element>
"""
ADDON = """<element name="extra" required="*">
  <element copy_data="true" required="*"/>
</element>
"""


class small_specification(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.spec = Path(scratch.name) / "spec"
        self.out = Path(scratch.name) / "tables"
        self.spec.mkdir()
        for name, text in (("root.sdf", ROOT), ("body.sdf", BODY), ("addon.sdf", ADDON)):
            self.write(name, text)

    def write(self, name, text):
        (self.spec / name).write_bytes(text.encode())

    def rows(self):
        return {name: [line.strip() for line in text.splitlines() if line.startswith("        ")]
                for name, text, _ in vocabulary_table.generated(self.spec)}

    def run_main(self):
        with contextlib.redirect_stdout(io.StringIO()):
            return vocabulary_table.main(["--spec", str(self.spec), "--out", str(self.out)])

    def refusal(self):
        with self.assertRaises(SystemExit) as refused:
            self.run_main()
        self.assertFalse(self.out.exists())
        message = str(refused.exception)
        self.assertTrue(message.endswith("nothing was written"), message)
        return message

    # Accepts whatever the directory holds, so that the run gets as far as the grammar.
    def refused_grammar(self):
        with mock.patch.object(vocabulary_table, "DIGEST", vocabulary_table.digest(self.spec)):
            return self.refusal()


class generation(small_specification):
    def test_rows_stand_breadth_first(self):
        self.assertEqual(self.rows()["sdf_elements_data.cpp"], [
            '{sdf_kind::none, "", 0, 2, 0, 1, false},',
            '{sdf_kind::none, "", 2, 3, 1, 1, false},',
            '{sdf_kind::text, "a \\042b\\042 \\134 c", 5, 0, 2, 0, false},',
            '{sdf_kind::numbers, "1.0", 5, 0, 2, 0, false},',
            '{sdf_kind::none, "", 5, 0, 2, 0, false},',
            '{sdf_kind::none, "", 5, 0, 2, 0, true},'])

    def test_the_place_says_how_often_and_the_definition_says_the_name(self):
        self.assertEqual(self.rows()["sdf_children_data.cpp"], [
            '{"part", sdf_occurs::any, 1},', '{"note", sdf_occurs::optional, 2},', '{"mass", sdf_occurs::required, 3},',
            '{"part", sdf_occurs::some, 4},', '{"extra", sdf_occurs::retired, 5},'])

    def test_an_attribute_has_to_be_written_only_where_its_required_is_one(self):
        self.assertEqual(self.rows()["sdf_attributes_data.cpp"], [
            '{"version", sdf_kind::text, "1.12", true},', '{"fixed", sdf_kind::truth, "false", false},'])

    def test_a_definition_included_twice_is_one_row(self):
        self.write("root.sdf", ROOT.replace("<element name=\"note\"", "<include filename=\"addon.sdf\" required=\"0\"/><element name=\"note\""))
        rows = self.rows()
        self.assertIn('{"extra", sdf_occurs::optional, 2},', rows["sdf_children_data.cpp"])
        self.assertIn('{"extra", sdf_occurs::retired, 2},', rows["sdf_children_data.cpp"])
        self.assertEqual(len(rows["sdf_elements_data.cpp"]), 6)

    def test_two_runs_write_the_same_bytes(self):
        with mock.patch.object(vocabulary_table, "DIGEST", vocabulary_table.digest(self.spec)):
            self.assertEqual(self.run_main(), 0)
            first = {path.name: path.read_bytes() for path in self.out.iterdir()}
            self.assertEqual(self.run_main(), 0)
        self.assertEqual(len(first), 3)
        self.assertEqual(first, {path.name: path.read_bytes() for path in self.out.iterdir()})


class pinned_files(small_specification):
    def test_other_files_are_refused_with_both_digests(self):
        message = self.refusal()
        self.assertIn(vocabulary_table.DIGEST, message)
        self.assertIn(vocabulary_table.digest(self.spec), message)

    def test_a_renamed_file_changes_the_digest(self):
        before = vocabulary_table.digest(self.spec)
        (self.spec / "addon.sdf").rename(self.spec / "added.sdf")
        self.assertNotEqual(vocabulary_table.digest(self.spec), before)


class grammar(small_specification):
    def test_an_unknown_tag_is_refused(self):
        self.write("addon.sdf", '<element name="extra" required="0"><choice/></element>')
        self.assertIn("<choice>", self.refused_grammar())

    def test_an_unknown_type_is_refused(self):
        self.write("body.sdf", BODY.replace('"double"', '"quaternion"'))
        self.assertIn("unknown type 'quaternion'", self.refused_grammar())

    def test_an_unknown_occurrence_is_refused(self):
        self.write("root.sdf", ROOT.replace('required="*"', 'required="2"'))
        self.assertIn("unknown required '2'", self.refused_grammar())

    def test_an_include_of_an_absent_file_is_refused(self):
        (self.spec / "addon.sdf").unlink()
        self.assertIn("addon.sdf", self.refused_grammar())

    def test_two_children_of_one_name_are_refused(self):
        self.write("root.sdf", ROOT.replace('"note"', '"part"'))
        self.assertIn("'part'", self.refused_grammar())

    def test_a_malformed_file_is_refused(self):
        self.write("body.sdf", BODY.replace("</element>", ""))
        self.assertIn("body.sdf is not well-formed", self.refused_grammar())

    def test_a_directory_without_a_root_is_refused(self):
        (self.spec / "root.sdf").unlink()
        self.assertIn("root.sdf", self.refused_grammar())


if __name__ == "__main__":
    unittest.main()
