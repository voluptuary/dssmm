#!/usr/bin/env python3
"""Exercise the workflow helper's branch/path safety rules."""
from pathlib import Path
import runpy
import unittest

ROOT = Path(__file__).resolve().parents[1]
flow = runpy.run_path(str(ROOT / 'scripts' / 'agent-flow.py'))


class AgentFlow(unittest.TestCase):
    def test_hardware_scope_rejects_foreign_and_root_paths(self):
        self.assertIsNone(flow['validate_scope'](['superfw/src/main.c', 'superfw/HANDOFF.md'], 'superfw'))
        self.assertIsNone(flow['validate_scope'](['ezfair/source/ezkernelnew.c'], 'ezfair'))
        for paths in (['README.md'], ['ezfblue/src/main.c'],
                      ['superfw/src/main.c', 'scripts/project.py']):
            with self.assertRaises(flow['FlowError']):
                flow['validate_scope'](paths, 'superfw')
        with self.assertRaises(flow['FlowError']):
            flow['validate_scope'](['ezfair/source/ezkernelnew.c', 'README.md'], 'ezfair')

    def test_root_scope_rejects_project_paths(self):
        self.assertIsNone(flow['validate_scope'](['AGENTS.md', 'docs/AGENT-WORKFLOW.md'], 'root'))
        for paths in (['superfw/src/main.c'], ['README.md', 'ezfblue/PROGRESS.md']):
            with self.assertRaises(flow['FlowError']):
                flow['validate_scope'](paths, 'root')

    def test_docs_scope_allows_cross_tree_docs_only(self):
        self.assertIsNone(flow['validate_scope'](
            ['README.md', 'AGENTS.md', 'ezfblue/AGENTS.md', 'docs/pointers.json',
             'ezfblue/docs/releases/v8.5.0-blue-publication.json',
             'scripts/check-doc-pointers.py', 'tests/test-doc-pointers.py'], 'docs'))
        for paths in (['superfw/src/main.c'], ['ezfblue/source/docs/private.json'],
                      ['projects.json'], ['scripts/project.py']):
            with self.assertRaises(flow['FlowError']):
                flow['validate_scope'](paths, 'docs')

    def test_empty_changes_and_unknown_scopes_fail(self):
        with self.assertRaises(flow['FlowError']):
            flow['validate_scope']([], 'root')
        with self.assertRaises(flow['FlowError']):
            flow['validate_scope'](['README.md'], 'other')


if __name__ == '__main__':
    unittest.main()
