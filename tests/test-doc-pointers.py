#!/usr/bin/env python3
"""Exercise the documentation pointer and current-state checker."""
from pathlib import Path
import json
import runpy
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
checker = runpy.run_path(str(ROOT / 'scripts' / 'check-doc-pointers.py'))


def fixture(root):
    (root / 'docs').mkdir()
    manifest = {
        'entries': [{'id': 'charter', 'path': 'AGENTS.md', 'heading': 'Test charter'}],
        'entrypoint_docs': ['AGENTS.md', 'docs/GUIDE.md'],
        'required_text': [{'file': 'docs/GUIDE.md', 'phrases': ['Build 928']}],
        'forbidden_text': [{'file': 'docs/GUIDE.md', 'phrases': ['old current claim']}],
        'inline_path_allowlist': ['build/', 'generated-output/'],
    }
    (root / 'docs' / 'pointers.json').write_text(json.dumps(manifest))
    (root / 'AGENTS.md').write_text('# Test charter\n\nRead [guide](docs/GUIDE.md).\n')
    (root / 'docs' / 'GUIDE.md').write_text(
        '# Guide\n\nCurrent build is Build 928. See `AGENTS.md`, `build/x.log`\nand `generated-output/absent-in-fresh-checkout/`.\n')


class DocPointers(unittest.TestCase):
    def test_valid_tree_passes(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            self.assertEqual([], checker['check'](root))

    def test_broken_link_heading_path_and_state_are_reported(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            (root / 'AGENTS.md').write_text('# Changed charter\n')
            guide = root / 'docs' / 'GUIDE.md'
            guide.write_text('# Renamed\n\nMissing [link](missing.md#old-heading) and `docs/missing.py`. old current claim.\n')
            issues = '\n'.join(checker['check'](root))
            self.assertIn('broken link', issues)
            self.assertIn('missing path pointer', issues)
            self.assertIn('stale pointer', issues)
            self.assertIn('stale current claim', issues)
            self.assertIn('missing heading', issues)


if __name__ == '__main__':
    unittest.main()
