#!/usr/bin/env python3
"""Ensure every registered project is included in the context-cost report."""
import json
from pathlib import Path
import runpy
import unittest


ROOT = Path(__file__).resolve().parents[1]
audit = runpy.run_path(str(ROOT / "scripts/audit-context-cost.py"))


class ContextCostCoverage(unittest.TestCase):
    def test_registered_projects_have_a_context_budget(self):
        projects = json.loads((ROOT / "projects.json").read_text(
            encoding="utf-8"
        ))["projects"]
        self.assertEqual(set(projects), set(audit["LANES"]))
        for project in projects:
            with self.subTest(project=project):
                for name in audit["TRIO"]:
                    self.assertTrue((ROOT / project / name).is_file())


if __name__ == "__main__":
    unittest.main()
