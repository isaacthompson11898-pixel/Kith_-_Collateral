"""Pipeline tests. Standard library only:  python content_pipeline/tests/test_pipeline.py

No Claude calls are made. Approval tests run on a throwaway copy of the crew folder.
"""
import argparse
import importlib.util
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CREW = Path(__file__).resolve().parents[2]
MODULE_PATH = CREW / "content_pipeline" / "run.py"


def load_run(path: Path):
    spec = importlib.util.spec_from_file_location(f"sd_run_{abs(hash(str(path)))}", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    # tests run against the paper build at M1, whatever mode/milestone Isaac's real config is in
    real = mod.parse_crew_config
    mod.parse_crew_config = lambda: {**real(), "mode": "paper", "project_root": "build", "milestone": "M1"}
    return mod


run = load_run(MODULE_PATH)


class PipelineUnitTests(unittest.TestCase):
    def test_tokenize_removes_common_words(self):
        self.assertIn("prokter", run.tokenize("Prokter is at the Dispatch counter"))
        self.assertNotIn("the", run.tokenize("Prokter is at the Dispatch counter"))

    def test_retrieval_prefers_matching_chunk(self):
        chunks = [
            {"source": "a", "heading": "Prokter", "start_line": 1, "end_line": 2, "text": "clipped procedural Dispatch clerk", "authority": 3.0},
            {"source": "b", "heading": "Dunes", "start_line": 1, "end_line": 2, "text": "wind over sand", "authority": 3.0},
        ]
        got = run.retrieve("Prokter Dispatch late", chunks, 1)
        self.assertEqual(got[0]["source"], "a")

    def test_type_ok_nullable(self):
        schema = {"npc_ids": ["prokter"], "hub_ids": ["kakuro"]}
        self.assertTrue(run.type_ok(None, "flag_id?", schema))
        self.assertTrue(run.type_ok("prokter", "npc_id", schema))
        self.assertFalse(run.type_ok("haron", "npc_id", schema))


class DriftGuardTests(unittest.TestCase):
    def setUp(self):
        self.schema = run.load_project_schema()
        self.existing = run.load_existing_rows(self.schema)
        self.task = {"id": "t.prokter.x", "kind": "dialogue", "npc_id": "prokter", "beat": "x", "description": "d", "query": "q"}

    def line(self, **kw):
        row = {"line_id": "t_prokter_x_01", "npc_id": "prokter", "beat": "x", "flag_id": None, "requires_flag_id": None,
               "speaker": "prokter", "line_text": "Board's open.", "next_line_id": None, "voice_tag_ref": "clipped", "provisional": True}
        row.update(kw)
        return {"status": "GENERATED", "dialogue": [row]}

    def errs(self, draft, needs=()):
        return run.content_rule_errors(self.task, draft, self.schema, self.existing, list(needs))

    def test_clean_row_passes(self):
        self.assertEqual(self.errs(self.line()), [])

    def test_numbers_in_text_fail(self):
        self.assertTrue(any("DA_Tuning" in e for e in self.errs(self.line(line_text="That's 64 Scrip."))))

    def test_player_name_fails_without_bond(self):
        self.assertTrue(any("player_name" in e for e in self.errs(self.line(line_text="Thanks, {player_name}."))))

    def test_reused_flag_fails(self):
        self.assertTrue(any("already set" in e for e in self.errs(self.line(flag_id="razzak.repair_letter"))))

    def test_dangling_links_fail(self):
        e = self.errs(self.line(next_line_id="nope_01", requires_flag_id="nobody.sets_this"))
        self.assertTrue(any("next_line_id" in x for x in e))
        self.assertTrue(any("requires_flag_id" in x for x in e))

    def test_open_need_forces_provisional(self):
        needs = [{"id": "N4", "what": "Voice tags are drafts. M1 Prokter/Solan lines provisional"}]
        self.assertTrue(any("provisional" in e for e in self.errs(self.line(provisional=False), needs)))
        self.assertEqual(self.errs(self.line(provisional=True), needs), [])

    def test_open_needs_parsed_from_status(self):
        ids = {n["id"] for n in run.open_needs()}
        self.assertTrue(ids, "STATUS.md should have open Needs rows")

    def test_bare_mode_auto_needs_api_key(self):
        import os
        old = os.environ.pop("ANTHROPIC_API_KEY", None)
        try:
            self.assertFalse(run.bare_mode_on())  # Pro login → never --bare
        finally:
            if old is not None:
                os.environ["ANTHROPIC_API_KEY"] = old


class ApprovalTests(unittest.TestCase):
    """approve/unapprove on a throwaway copy of the crew folder."""

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="sd_crew_"))
        shutil.copytree(CREW, self.tmp / "crew", ignore=shutil.ignore_patterns("_safepoints", "_backups", "runs", ".git", "__pycache__"))
        (self.tmp / "crew" / "runs").mkdir(exist_ok=True)
        shutil.copytree(CREW / "runs", self.tmp / "crew" / "runs", dirs_exist_ok=True)
        self.crew = self.tmp / "crew"
        self.r = load_run(self.crew / "content_pipeline" / "run.py")
        self.content = self.crew / "build" / "Docs" / "Content"
        self.before = sorted(p.name for p in self.content.iterdir())

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def make_run(self, rid, rows, task_id="clerks.prokter.contract_accept", schema_version=1):
        d = self.crew / "content_pipeline" / "runs" / rid
        d.mkdir(parents=True)
        (d / "run_manifest.json").write_text(json.dumps({"run_id": rid, "pack": "clerks", "milestone": "M1", "task_ids": [task_id], "approved": False}))
        (d / "final.json").write_text(json.dumps({"schema_version": schema_version, "tasks": [{"task_id": task_id, "status": "PASS", "pending_needs": ["N4"]}],
                                                  "content": {"letters": [], "contracts": [], "dialogue": rows}}))
        return rid

    def row(self, **kw):
        row = {"line_id": "clerks_prokter_contract_accept_01", "npc_id": "prokter", "beat": "contract_accept", "flag_id": None,
               "requires_flag_id": None, "speaker": "prokter", "line_text": "Signed. Go.", "next_line_id": None,
               "voice_tag_ref": "clipped", "provisional": True}
        row.update(kw)
        return row

    def approve(self, rid, **kw):
        ns = argparse.Namespace(run_id=rid, allow_partial=False, yes=True, ignore_milestone=False)
        for k, v in kw.items():
            setattr(ns, k, v)
        return self.r.approve_command(ns)

    def unchanged(self):
        self.assertEqual(sorted(p.name for p in self.content.iterdir()), self.before)

    def test_good_run_approves_logs_and_unapproves(self):
        rid = self.make_run("20261006-000001_clerks", [self.row()])
        self.assertEqual(self.approve(rid), 0)
        new = [p for p in self.content.iterdir() if "_generated_" in p.name]
        self.assertEqual(len(new), 1)
        ledger = (self.crew / "content_pipeline" / "APPROVED.md").read_text()
        self.assertIn(rid, ledger)
        self.assertIn("PENDING", ledger)
        self.assertTrue(any((self.crew / "_safepoints").glob("*before-approve*.zip")))
        self.assertEqual(self.r.unapprove_command(argparse.Namespace(run_id=rid, yes=True, force=False)), 0)
        self.unchanged()
        self.assertIn("WITHDRAWN", (self.crew / "content_pipeline" / "APPROVED.md").read_text())

    def test_flag_clash_refused_and_nothing_written(self):
        rid = self.make_run("20261006-000002_clerks", [self.row(flag_id="razzak.repair_letter")])
        with self.assertRaises(self.r.PipelineError):
            self.approve(rid)
        self.unchanged()

    def test_old_schema_version_refused(self):
        rid = self.make_run("20261006-000003_clerks", [self.row()], schema_version=0)
        with self.assertRaises(self.r.PipelineError):
            self.approve(rid)
        self.unchanged()

    def test_future_milestone_refused(self):
        rid = self.make_run("20261006-000004_clerks", [self.row(line_id="clerks_prokter_delivery_late_01", beat="delivery_late")],
                            task_id="clerks.prokter.delivery_late")
        with self.assertRaises(self.r.PipelineError):
            self.approve(rid)
        self.unchanged()

    def test_validator_rejection_rolls_back_everything(self):
        rid = self.make_run("20261006-000005_clerks", [self.row()])
        self.r.validator_content_failures = lambda: ["[FAIL] content/x  simulated"]
        with self.assertRaises(self.r.PipelineError):
            self.approve(rid)
        self.unchanged()
        self.assertFalse(list(self.content.glob("*.partial")))
        m = json.loads((self.crew / "content_pipeline" / "runs" / rid / "run_manifest.json").read_text())
        self.assertFalse(m["approved"])

    def test_unapprove_refuses_hand_edited_files(self):
        rid = self.make_run("20261006-000006_clerks", [self.row()])
        self.approve(rid)
        f = next(p for p in self.content.iterdir() if "_generated_" in p.name)
        f.write_text(f.read_text().replace("Signed. Go.", "Signed. Off you go."))
        with self.assertRaises(self.r.PipelineError):
            self.r.unapprove_command(argparse.Namespace(run_id=rid, yes=True, force=False))
        self.assertTrue(f.exists())


class SafepointTests(unittest.TestCase):
    def test_break_then_restore(self):
        tmp = Path(tempfile.mkdtemp(prefix="sd_sp_"))
        try:
            shutil.copytree(CREW, tmp / "crew", ignore=shutil.ignore_patterns("_safepoints", "_backups", ".git", "__pycache__"))
            crew = tmp / "crew"
            cfg = crew / "config.md"  # pin the copy to the paper build
            cfg.write_text("\n".join("- project_root: build" if l.startswith("- project_root:") else
                                     "- mode: paper" if l.startswith("- mode:") else l
                                     for l in cfg.read_text(encoding="utf-8").splitlines()) + "\n", encoding="utf-8")
            sp = [sys.executable, str(crew / "tools" / "safepoint.py")]
            h = crew / "build" / "Source" / "KithCollateral" / "SD" / "SDClock.h"
            original = h.read_text()
            subprocess.run(sp + ["save", "baseline"], check=True, capture_output=True)
            h.write_text(original + "\n#error broken by an agent\n")
            (crew / "tools" / "evil.py").write_text("x")
            lane = subprocess.run(sp + ["lane", "baseline", "mechanic"], capture_output=True, text=True)
            self.assertEqual(lane.returncode, 1, lane.stdout)  # tools/ is protected
            subprocess.run(sp + ["restore", "baseline", "--yes"], check=True, capture_output=True)
            self.assertEqual(h.read_text(), original)
            self.assertFalse((crew / "tools" / "evil.py").exists())
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    unittest.main(verbosity=1)
