#!/usr/bin/env python3
"""Exercise the common registry, hardware boundaries and PR changed-path checks."""
from pathlib import Path
import json
import runpy
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
policy = runpy.run_path(str(ROOT / 'scripts/project_policy.py'))


def fixture(root):
    records = {t: {'directory': t} for t in sorted(policy['TARGETS'])}
    (root / 'projects.json').write_text(json.dumps({'projects': records}))
    for name in ('AGENTS.md', 'HANDOFF.md', 'PROGRESS.md', 'Makefile', 'LICENSE', 'README.md'):
        (root / name).write_text('')
    for directory in ('docs', 'scripts', 'tests', '.devcontainer', '.github'):
        (root / directory).mkdir()
        (root / directory / '.gitkeep').write_text('') if directory != 'scripts' else None
    for target in records:
        project = root / target
        project.mkdir()
        (project / 'project.json').write_text(json.dumps({'id': target}))
        if target == 'superfw':
            (project / 'README.md').write_text('SuperFW upstream fixture\n')
            (project / 'Makefile').write_text('')
            (project / 'COPYING').write_text('GPL fixture\n')
            (project / 'src').mkdir()
            (project / 'src/main.c').write_text('')
            (project / '.github/workflows').mkdir(parents=True)
            (project / '.github/workflows/build.yml').write_text('')
            metadata = {'id': target, 'upstream': 'https://github.com/davidgfnet/superfw', 'upstream_commit': 'fixture'}
            (project / 'project.json').write_text(json.dumps(metadata))
        else:
            source = project / ('targets/blue/source' if target == 'ezfblue' else 'source')
            source.mkdir(parents=True)
            (source / ('ezbluekernel.c' if target == 'ezfblue' else 'ezkernelnew.c')).write_text('')
            if target == 'ezfair':
                metadata = {
                    'id': target,
                    'upstream': 'https://github.com/ezflash-team/ezairkernel',
                    'upstream_commit': 'ceab997cce40f87d99e03dd807818520c577b00a',
                    'upstream_license': 'Apache-2.0',
                }
                (project / 'project.json').write_text(json.dumps(metadata))
                (project / 'LICENSE').write_text('Apache fixture\n')
                (project / 'COPYING-GPL-2.0').write_text('GPL fixture\n')
                (project / 'CREDITS.md').write_text('AIR credits fixture\n')
                (project / 'scripts').mkdir()
                (project / 'scripts/verify-air.sh').write_text('')
        for name in ('AGENTS.md', 'HANDOFF.md', 'PROGRESS.md', 'Makefile'):
            (project / name).write_text('')


class Isolation(unittest.TestCase):
    def validate(self, root, expected=None, branch=None, extra=None):
        names = [str(p.relative_to(root)) for p in root.rglob('*') if p.is_file() or p.is_symlink()]
        names.extend(extra or [])
        tracked = b''.join(b'H ' + name.encode() + b'\0' for name in names)
        with patch.object(policy['subprocess'], 'check_output', return_value=tracked):
            policy['validate_layout'](root, expected, branch)

    def test_pr_boundaries_and_scope(self):
        for target in policy['TARGETS']:
            policy['validate_pr']('dssmm', target, [target + '/source/fix.c', target + '/PROGRESS.md'])
            policy['validate_pr'](target, 'dssmm')
            policy['validate_pr'](target, 'feature/proposed-fix', [target + '/source/fix.c'])
            with self.assertRaises(ValueError):
                policy['validate_pr'](target, 'feature/proposed-fix', ['README.md'])
            with self.assertRaises(ValueError):
                policy['validate_pr']('dssmm', target)
            for path in ['README.md', 'scripts/project.py', next(t for t in policy['TARGETS'] if t != target) + '/source/file.c']:
                with self.assertRaises(ValueError):
                    policy['validate_pr']('dssmm', target, [path])
            for other in policy['TARGETS'] - {target}:
                with self.assertRaises(ValueError):
                    policy['validate_pr'](other, target, [])

    def test_ci_target_selection(self):
        all_targets = sorted(policy['TARGETS'])
        self.assertEqual([], policy['select_ci_targets']([]))
        self.assertEqual([], policy['select_ci_targets'](
            ['AGENTS.md', 'docs/pointers.json', 'superfw/docs/UI-PARITY.md']))
        self.assertEqual(['superfw'], policy['select_ci_targets'](
            ['superfw/HANDOFF.md', 'superfw/src/menu.c']))
        self.assertEqual(['ezfair'], policy['select_ci_targets'](
            ['ezfair/source/ezkernelnew.c']))
        self.assertEqual(['ezfblue', 'superfw'], policy['select_ci_targets'](
            ['superfw/src/menu.c', 'ezfblue/source/ezbluekernel.c']))
        self.assertEqual(['superfw'], policy['select_ci_targets'](
            ['superfw/src/menu.c', 'docs/pointers.json']))
        self.assertEqual([], policy['select_ci_targets'](
            ['superfw/scripts/verify.sh', 'superfw/scripts/test-satoru-mgba.sh',
             'ezfomegade/tests/test-satoru-payload.py', 'ezfblue/scripts/verify-blue-port.sh']))
        self.assertEqual(['superfw'], policy['select_ci_targets'](
            ['superfw/scripts/build.sh', 'ezfomega/scripts/test-native-launch-mgba.sh']))
        self.assertEqual([], policy['ci_targets_for_event'](
            'pull_request', 'superfw', 'superfw', 'feature/test', ['superfw/scripts/verify.sh']))
        for path in ['Makefile', 'projects.json', 'scripts/project.py',
                     '.devcontainer/Dockerfile', 'third_party/satoru/src/ui.c']:
            self.assertEqual(all_targets, policy['select_ci_targets']([path]))
        for path in ['.github/workflows/kernel.yml', 'scripts/project_policy.py',
                     'scripts/agent-flow.py', 'tests/test-project-isolation.py',
                     'README.md', 'LICENSE']:
            self.assertEqual([], policy['select_ci_targets']([path]))
        self.assertEqual(all_targets, policy['select_ci_targets'](None))
        self.assertEqual(['ezfomega'], policy['ci_targets_for_event'](
            'push', 'ezfomega', '', '', ['ezfomega/source/file.c']))
        self.assertEqual(['ezfair'], policy['ci_targets_for_event'](
            'push', 'ezfair', '', '', ['ezfair/source/ezkernelnew.c']))
        self.assertEqual(['ezfomega'], policy['ci_targets_for_event'](
            'push', 'ezfomega', '', '', ['ezfomega/source/file.c', 'docs/pointers.json']))
        self.assertEqual([], policy['ci_targets_for_event'](
            'push', 'ezfomega', '', '', ['.github/workflows/kernel.yml',
                                         'scripts/project_policy.py']))
        self.assertEqual(['ezfomega'], policy['ci_targets_for_event'](
            'push', 'ezfomega', '', '', None))
        self.assertEqual(['ezfblue'], policy['ci_targets_for_event'](
            'pull_request', 'ezfblue', 'ezfblue', 'feature/fix', ['ezfblue/source/file.c']))
        self.assertEqual(['superfw'], policy['ci_targets_for_event'](
            'pull_request', 'dssmm', 'dssmm', 'superfw', ['superfw/src/menu.c']))
        self.assertEqual(['ezfair'], policy['ci_targets_for_event'](
            'pull_request', 'dssmm', 'dssmm', 'ezfair', ['ezfair/source/ezkernelnew.c']))
        self.assertEqual([], policy['ci_targets_for_event'](
            'push', 'superfw', 'superfw', '', ['superfw/HANDOFF.md']))
        self.assertEqual(all_targets, policy['ci_targets_for_event'](
            'workflow_dispatch', 'dssmm', '', '', []))

    def test_identical_layout_on_all_branches(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            for branch in policy['TARGETS'] | {'dssmm'}:
                self.validate(root, branch=branch)
            # Packaging/capture helpers contain no cartridge-specific protocol.
            for tool in ['scripts/prepare-folder-art.py', 'scripts/record-menu-preview.py',
                         'scripts/assemble-menu-previews.py', 'third_party/satoru/src/ui.c']:
                self.validate(root, extra=[tool])
            for path in ['source/driver.c', 'scripts/flash-de.py', 'targets/ezfomega/Makefile']:
                with self.assertRaises(ValueError):
                    self.validate(root, extra=[path])
            records = {'ezfomega': {'directory': 'ezfomega'}}
            (root / 'projects.json').write_text(json.dumps({'projects': records}))
            with self.assertRaises(ValueError):
                self.validate(root, branch='ezfomega')

    def test_identity_duplicates_and_symlink_escape(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            project = root / 'ezfomega'
            (project / '.github').mkdir()
            with self.assertRaises(ValueError):
                self.validate(root)
            (project / '.github').rmdir()
            (project / 'project.json').write_text('{"id":"ezfomegade"}')
            with self.assertRaises(ValueError):
                self.validate(root)
            (project / 'project.json').write_text('{"id":"ezfomega"}')
            (project / 'source/external').symlink_to(root / 'ezfomegade/source', target_is_directory=True)
            with self.assertRaises(ValueError):
                self.validate(root)

    def test_superfw_provenance_and_upstream_workflows_are_project_local(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            self.validate(root, expected='superfw', branch='superfw')
            project = root / 'superfw'
            (project / 'project.json').write_text(json.dumps({'id': 'superfw', 'upstream': 'https://example.invalid', 'upstream_commit': 'fixture'}))
            with self.assertRaises(ValueError):
                self.validate(root, expected='superfw', branch='superfw')

    def test_air_provenance_and_firmware_package_exclusions(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            project = root / 'ezfair'
            metadata = {
                'id': 'ezfair',
                'upstream': 'https://github.com/ezflash-team/ezairkernel',
                'upstream_commit': 'ceab997cce40f87d99e03dd807818520c577b00a',
                'upstream_license': 'Apache-2.0',
            }
            (project / 'project.json').write_text(json.dumps(metadata))
            for name in ('LICENSE', 'COPYING-GPL-2.0', 'CREDITS.md', 'scripts/verify-air.sh'):
                path = project / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('')
            self.validate(root, expected='ezfair', branch='ezfair')
            (project / 'image.bin').write_bytes(b'firmware')
            with self.assertRaises(ValueError):
                self.validate(root, expected='ezfair', branch='ezfair')

    def test_deleted_directory_is_not_sparse_checkout(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fixture(root)
            names = [str(p.relative_to(root)) for p in root.rglob('*') if p.is_file()]
            import shutil
            shutil.rmtree(root / 'ezfblue')
            tracked = b''.join(b'H ' + name.encode() + b'\0' for name in names)
            with patch.object(policy['subprocess'], 'check_output', return_value=tracked):
                with self.assertRaises(ValueError):
                    policy['validate_layout'](root)


if __name__ == '__main__':
    unittest.main()
