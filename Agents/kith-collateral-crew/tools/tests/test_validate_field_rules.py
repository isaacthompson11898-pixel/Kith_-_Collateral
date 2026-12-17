"""field_rules tests for tools/validate.py (DEC-0041):  python -m unittest tools/tests/test_validate_field_rules.py"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import validate  # noqa: E402

RULES = {"key": {"pattern": "^[a-z][a-z0-9_]*([.][a-z][a-z0-9_]*)+$"}, "text": {"forbid_pattern": "[0-9]"}}


def schema(rules=RULES):
    spec = {"array_key": "rows", "id_field": "key", "row_struct": "FX", "fields": {"key": "string", "text": "string"}}
    if rules is not None:
        spec["field_rules"] = rules
    return {"schema_version": 1, "files": {"ui_text.json": spec}, "npc_ids": [], "hub_ids": []}


def run(row, sch):
    validate.results.clear()
    validate.ROWS_BY_TYPE.clear()
    root = Path(tempfile.mkdtemp())
    (root / "Docs" / "Content").mkdir(parents=True)
    (root / "Docs" / "Content" / "ui_text.json").write_text(
        json.dumps({"schema_version": 1, "rows": [row]}), encoding="utf-8")
    validate.check_content(root, sch)
    return validate.results[-1]


class FieldRules(unittest.TestCase):
    def test_valid_row_passes(self):
        self.assertEqual(run({"key": "hud.fare", "text": "Take scrip"}, schema())[0], "PASS")

    def test_bad_key_fails_pattern(self):
        st, _, d = run({"key": "BadKey", "text": "ok"}, schema())
        self.assertEqual(st, "FAIL")
        self.assertIn("does not match", d)

    def test_digit_fails_forbid_pattern(self):
        st, _, d = run({"key": "hud.fare", "text": "Take 5 scrip"}, schema())
        self.assertEqual(st, "FAIL")
        self.assertIn("matches forbidden", d)

    def test_bad_schema_rules_fail_load(self):
        for bad in ({"text": {"pattern": "("}}, {"text": {"nope": "x"}}, {"ghost": {"pattern": "x"}}):
            with self.subTest(bad=bad):
                crew = Path(tempfile.mkdtemp())
                (crew / "contracts").mkdir()
                (crew / "contracts" / "content.schema.json").write_text(json.dumps(schema(bad)), encoding="utf-8")
                old, validate.CREW = validate.CREW, crew
                validate.results.clear()
                try:
                    self.assertIsNone(validate.load_schema())
                finally:
                    validate.CREW = old
                self.assertEqual(validate.results[-1][0], "FAIL")

    def test_no_field_rules_unchanged(self):
        self.assertEqual(run({"key": "BadKey", "text": "Take 5 scrip"}, schema(None))[0], "PASS")


if __name__ == "__main__":
    unittest.main()
