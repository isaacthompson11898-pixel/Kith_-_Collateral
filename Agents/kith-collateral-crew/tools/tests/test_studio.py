"""Studio tool tests (no Claude calls, no Blender, no Unreal):  python tools/tests/test_studio.py"""
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

CREW = Path(__file__).resolve().parents[2]
TOOLS = CREW / "tools"
sys.path.insert(0, str(TOOLS))


def copy_crew() -> Path:
    tmp = Path(tempfile.mkdtemp(prefix="sd_studio_"))
    shutil.copytree(CREW, tmp / "crew", ignore=shutil.ignore_patterns(
        "_safepoints", "_backups", ".git", "__pycache__", "telemetry", "runs"))
    (tmp / "crew" / "runs").mkdir()
    # tests run against the paper build, whatever mode Isaac's real config is in
    cfg = tmp / "crew" / "config.md"
    cfg.write_text(re.sub(r"(?m)^- mode:.*$", "- mode: paper", re.sub(
        r"(?m)^- project_root:.*$", "- project_root: build", cfg.read_text(encoding="utf-8"))), encoding="utf-8")
    return tmp / "crew"


def py(crew: Path, *args):
    p = subprocess.run([sys.executable, *args], cwd=crew, capture_output=True, text=True)
    return p.returncode, p.stdout + p.stderr


class KnowledgeTests(unittest.TestCase):
    def test_records_pass(self):
        code, out = py(CREW, "tools/kb.py", "check")
        self.assertEqual(code, 0, out)

    def test_l0_under_budget(self):
        import kb
        self.assertLess(kb.tokens((CREW / "knowledge/L0.md").read_text(encoding="utf-8")), 1000)

    def test_every_npc_has_a_record(self):
        schema = json.loads((CREW / "contracts/content.schema.json").read_text(encoding="utf-8"))
        for npc in schema["npc_ids"]:
            if npc != "player":
                self.assertTrue((CREW / f"knowledge/records/characters/{npc}.yaml").exists(), npc)

    def test_voice_tags_match_existing_content(self):
        import yaml
        rows = json.loads((CREW / "build/Docs/Content/dialogue_m1.json").read_text(encoding="utf-8"))["lines"]
        for r in rows:
            rec = yaml.safe_load((CREW / f"knowledge/records/characters/{r['speaker']}.yaml").read_text(encoding="utf-8"))
            if rec["voice_tag_ref"] != r["voice_tag_ref"]:
                # a line written in an older voice must stay provisional until it is rewritten
                self.assertTrue(r.get("provisional"), f'{r["line_id"]}: voice changed but line is not provisional')


class ToolTests(unittest.TestCase):
    def test_datatables_reproduce_existing_csvs(self):
        code, out = py(CREW, "tools/build_datatables.py", "--check")
        self.assertEqual(code, 0, out)

    def test_log_compress_finds_root_error(self):
        import log_compress
        log = "\n".join(["[1/900] Compile x.cpp"] * 3000 + [
            r"G:\Unreal Projects\P\Source\P\SD\SDClock.cpp(12): error C2065: 'X': undeclared identifier",
            "error LNK2019: unresolved external symbol", "Result: Failed"])
        d = log_compress.compress(log)
        self.assertEqual(d["status"], "FAILED")
        self.assertEqual(d["error_class"], "compile")
        self.assertTrue(d["affected_file"].endswith("SDClock.cpp"))
        self.assertLessEqual(len(d["relevant_lines"]), 20)

    def test_blender_rules(self):
        from blender_validate import evaluate
        ok = dict(type="MESH", scale=(1, 1, 1), rotation=(0, 0, 0), uv_layers=1, empty_slots=0, nonmanifold=0,
                  loose_verts=0, zero_faces=0, flipped=0)
        good = [dict(ok, name="SM_Prop_Crate", tris=400), dict(ok, name="UCX_SM_Prop_Crate_01", tris=12)]
        self.assertEqual(evaluate(good, 1500)["status"], "PASS")
        bad = [dict(ok, name="Cube.001", tris=2500)]
        r = evaluate(bad, 1500)
        self.assertEqual(r["status"], "FAIL")
        self.assertTrue(any("LOD1" in e for e in r["errors"]))

    def test_ue_wrapper_refuses_blueprint_only_project(self):
        import ue
        tmp = Path(tempfile.mkdtemp())
        (tmp / "P.uproject").write_text('{"FileVersion": 3, "Plugins": []}', encoding="utf-8")
        old = ue.paths
        ue.paths = lambda c: (tmp, tmp / "P.uproject", tmp)
        try:
            _, _, _, problems = ue.preflight({"mode": "live"})
        finally:
            ue.paths = old
        self.assertTrue(any("Blueprint-only" in p for p in problems))

    def test_events_route(self):
        crew = copy_crew()
        code, out = py(crew, "tools/events.py", "emit", "ASSET_READY", "asset=speeder_base")
        self.assertEqual(code, 0, out)
        code, out = py(crew, "tools/events.py", "drain")
        self.assertIn("wake: art", out)
        self.assertFalse(list((crew / "events/inbox").glob("*.json")))


class ContractTests(unittest.TestCase):
    def setUp(self):
        self.crew = copy_crew()

    def fill(self, path: Path, **kw):
        import yaml
        d = yaml.safe_load(path.read_text(encoding="utf-8"))
        d.update(objective="Write two Solan lines for an on-time delivery", reason="test",
                 files_allowed=["Docs/Content/dialogue_test.json"], expected_output=["2 rows"],
                 acceptance_criteria=["validator passes"], approval_level=2, token_budget=6000)
        d["context"]["records"] = ["character/solan"]
        d.update(kw)
        path.write_text(yaml.safe_dump(d, sort_keys=False), encoding="utf-8")

    def test_round_trip_and_lane(self):
        c = self.crew
        code, out = py(c, "tools/jobs.py", "new", "design", "kc-dialogue-writer")
        cpath = c / out.strip()
        self.fill(cpath)
        self.assertEqual(py(c, "tools/jobs.py", "check", str(cpath))[0], 0)
        cid = cpath.stem
        py(c, "tools/safepoint.py", "save", cid)
        (c / "build/Docs/Content/dialogue_test.json").write_text('{"schema_version":1,"lines":[]}')
        (c / "jobs/results" / f"{cid}.result.yaml").write_text(
            f"contract_id: {cid}\nstatus: COMPLETE\nsummary: done\nfiles_changed: []\nvalidation: {{}}\n"
            "acceptance: {met: 1, of: 1}\nissues: []\ndependency_required: null\nescalation: null\n"
            "usage: {tokens_in: 1, tokens_out: 1, attempts: 1}\n")
        self.assertEqual(py(c, "tools/jobs.py", "lane", cid, cid)[0], 0)
        (c / "gdd/MASTER_GDD.md").write_text("tampered")
        code, out = py(c, "tools/jobs.py", "lane", cid, cid)
        self.assertEqual(code, 1, out)
        self.assertIn("gdd/MASTER_GDD.md", out)
        code, out = py(c, "tools/jobs.py", "close", cid, "ACCEPT")
        self.assertEqual(code, 0, out)
        self.assertTrue((c / "telemetry/usage.jsonl").exists())

    def test_refusals(self):
        c = self.crew
        self.assertEqual(py(c, "tools/jobs.py", "new", "art", "kc-cpp-engineer")[0], 1)
        code, out = py(c, "tools/jobs.py", "new", "design", "kc-dialogue-writer")
        cpath = c / out.strip()
        self.fill(cpath, approval_level=1, files_allowed=["gdd/**"])
        code, out = py(c, "tools/jobs.py", "check", str(cpath))
        self.assertEqual(code, 1)
        self.assertIn("approval_level 2", out)

    def test_gate_writes_table(self):
        code, out = py(self.crew, "tools/gate.py", "--milestone", "M1")
        self.assertIn("| validator | PASS", out)
        self.assertTrue((self.crew / "reports/M1-gate-checks.md").exists())


if __name__ == "__main__":
    unittest.main(verbosity=1)


def test_mcp_merge_keeps_existing_servers():
    import importlib.util
    spec = importlib.util.spec_from_file_location("mcp_merge", CREW / "tools" / "mcp_merge.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    src = {"mcpServers": {"unreal-mcp": {"url": "new"}, "linear": {"url": "https://mcp.linear.app/mcp"}}}
    dst = {"mcpServers": {"unreal-mcp": {"url": "isaacs"}, "blender": {"command": "x"}}}
    added = m.merge(src, dst)
    assert added == ["linear"]
    assert dst["mcpServers"]["unreal-mcp"]["url"] == "isaacs"
    assert "blender" in dst["mcpServers"]
