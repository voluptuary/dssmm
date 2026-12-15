#!/usr/bin/env python3
"""Validate the shared tree, hardware PR scope and hosted CI target selection."""
import argparse
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TARGETS = {'ezfomegade', 'ezfomega', 'ezfblue', 'ezfair', 'superfw'}
UNIVERSAL = {'.devcontainer', '.editorconfig', '.git-blame-ignore-revs', '.gitattributes',
             '.github', '.gitignore', '.ignore', 'AGENTS.md', 'CREDITS.md', 'HANDOFF.md', 'LICENSE',
             'Makefile', 'PROGRESS.md', 'README.md', 'docs', 'harnesses', 'projects.json', 'release-assets', 'scripts', 'src', 'tests',
             'test-roms', 'third_party'}
SHARED_TOOLS = {'scripts/project.py', 'scripts/project_policy.py',
                'scripts/boot_harness_common.py',
                'scripts/agent-flow.py', 'scripts/check-doc-pointers.py',
                'scripts/build-site.py', 'scripts/check-snapshots.py',
                'scripts/prepare-folder-art.py', 'scripts/compare-menu-captures.py',
                'scripts/record-menu-preview.py', 'scripts/assemble-menu-previews.py',
                'scripts/assemble-showcase-gifs.py',
                'scripts/game-art-gen.py',
                'scripts/audit-context-cost.py', 'scripts/verify-shared-sd-image.sh',
                'harnesses/run.py'}


# Shared files that can change a kernel build outcome. Policy, workflow, tests
# and documentation do not alter firmware bytes and must not schedule kernels.
CI_BUILD_FILES = {'Makefile', 'projects.json', 'scripts/project.py'}
CI_BUILD_PREFIXES = ('.devcontainer/', 'third_party/')


def is_docs_path(name):
  parts = Path(name).parts
  return name.endswith('.md') or 'docs' in parts


def is_kernel_input(name):
  """Classify paths relative to a hardware project."""
  if is_docs_path(name) or name in {'project.json', 'COPYING'} or name.startswith('tests/'):
    return False
  if name.startswith('scripts/'):
    script = Path(name).name
    if script.startswith(('test-', 'test_', 'verify-', 'verify_')):
      return False
    if script in {'verify.sh', 'run-host-test-suite.sh'}:
      return False
  return True


def select_ci_targets(changed_paths):
  """Choose kernels from changed paths; only shared build inputs select all."""
  if changed_paths is None:
    return sorted(TARGETS)
  paths = [name for name in changed_paths if name]
  if not paths or all(is_docs_path(name) for name in paths):
    return []
  if any(name in CI_BUILD_FILES or name.startswith(CI_BUILD_PREFIXES) for name in paths):
    return sorted(TARGETS)
  return sorted({root for name in paths for root, _, path in [name.partition('/')]
                 if root in TARGETS and is_kernel_input(path)})


def ci_targets_for_event(event, branch, base_branch, head_branch, changed_paths):
  """Scope hosted checks by event and path without skipping a hardware lane."""
  if event == 'workflow_dispatch':
    return sorted(TARGETS)
  targets = select_ci_targets(changed_paths)
  if not targets:
    return []
  if branch in TARGETS and head_branch != 'dssmm':
    if changed_paths is None:
      return [branch]
    if targets == sorted(TARGETS):
      return targets
    if branch in targets:
      return [branch]
    return targets
  if base_branch in TARGETS and head_branch and head_branch != 'dssmm':
    return [base_branch]
  return targets


def has_commit(root, ref):
  if not ref:
    return False
  return subprocess.run(['git', '-C', str(root), 'cat-file', '-e', ref + '^{commit}'],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0


def validate_pr(base, head, changed_paths=None):
    if head in TARGETS and base in TARGETS and head != base:
        raise ValueError('Integrate hardware branches through dssmm, not directly across models')
    if head in TARGETS and base == 'dssmm':
        if changed_paths is None:
            raise ValueError('Hardware PR scope requires base and head commit IDs')
        foreign = [name for name in changed_paths if not name.startswith(head + '/')]
        if foreign:
            raise ValueError('Hardware PR changes files outside ' + head + '/: ' + ', '.join(foreign[:8]))
    if base in TARGETS and head and head != 'dssmm':
        if changed_paths is None:
            raise ValueError('Hardware feature PR scope requires base and head commit IDs')
        if any(not name.startswith(base + '/') for name in changed_paths):
            raise ValueError('Feature PR must stay inside ' + base + '/; route shared changes through dssmm')
    # dssmm -> hardware is an integration sync of the same complete tracked tree.


def changed_since_base(root, base_ref, head_ref):
    ancestor = subprocess.check_output(['git', '-C', str(root), 'merge-base', base_ref, head_ref], text=True).strip()
    # --no-renames includes both sides of a moved file, preventing scope escapes.
    raw = subprocess.check_output(['git', '-C', str(root), 'diff', '--name-only', '--no-renames', '-z', ancestor, head_ref, '--'])
    return [name.decode() for name in raw.split(b'\0') if name]


def validate_project(root, target):
    identity = json.loads((root / 'project.json').read_text())['id']
    if identity != target:
        raise ValueError('Hardware identity mismatch')
    foreign = {p.name for p in (root / 'targets').iterdir() if p.is_dir()} if (root / 'targets').exists() else set()
    if foreign != ({'blue'} if target == 'ezfblue' else set()):
        raise ValueError('Project contains foreign hardware directories')
    if target == 'superfw':
        if not all((root / name).is_file() for name in ('README.md', 'Makefile', 'COPYING', 'src/main.c')):
            raise ValueError('SuperFW project is missing upstream firmware files')
        metadata = json.loads((root / 'project.json').read_text())
        if metadata.get('upstream') != 'https://github.com/davidgfnet/superfw' or not metadata.get('upstream_commit'):
            raise ValueError('SuperFW upstream provenance is missing')
    elif target == 'ezfblue':
        if (root / 'source').exists() or not (root / 'targets/blue/source/ezbluekernel.c').exists():
            raise ValueError('BLUE must contain only its own firmware source')
    elif target == 'ezfair':
        metadata = json.loads((root / 'project.json').read_text())
        if (metadata.get('upstream') != 'https://github.com/ezflash-team/ezairkernel'
                or metadata.get('upstream_commit') != 'ceab997cce40f87d99e03dd807818520c577b00a'
                or metadata.get('upstream_license') != 'Apache-2.0'):
            raise ValueError('AIR upstream provenance is missing or unexpected')
        if not (root / 'source/ezkernelnew.c').exists():
            raise ValueError('Missing EZ-FLASH AIR kernel source')
        required = ('LICENSE', 'COPYING-GPL-2.0', 'CREDITS.md', 'scripts/verify-air.sh')
        if not all((root / name).is_file() for name in required):
            raise ValueError('AIR license, credit or verifier records are missing')
        excluded = ('image.bin', 'Link_kernel_image.exe',
                    'source/deair_FW3.bin', 'source/deair_FW3.h')
        if any((root / name).exists() for name in excluded):
            raise ValueError('AIR project must not contain firmware images or Windows linker binaries')
    elif not (root / 'source/ezkernelnew.c').exists():
        raise ValueError('Missing DE/OMEGA firmware source')
    for path in root.rglob('*'):
        if path.is_symlink() and not path.resolve().is_relative_to(root.resolve()):
            raise ValueError('Project contains an external symlink: ' + str(path))
    for name in ('AGENTS.md', 'HANDOFF.md', 'PROGRESS.md', 'Makefile'):
        if not (root / name).is_file():
            raise ValueError('Missing project requirement: ' + name)
    for name in ('.devcontainer', '.gitattributes', 'scripts/project.py', 'scripts/project_policy.py'):
        if (root / name).exists():
            raise ValueError('Universal infrastructure duplicated inside project: ' + name)
    if target != 'superfw' and (root / '.github').exists():
        raise ValueError('Universal CI duplicated inside project')


def validate_layout(root, expected=None, branch=None):
    records = json.loads((root / 'projects.json').read_text())['projects']
    if set(records) != TARGETS:
        raise ValueError('Every branch must track all five projects in the common registry')
    raw = subprocess.check_output(['git', '-C', str(root), 'ls-files', '-t', '-z'])
    entries = {entry[2:].decode(): entry[:1] == b'S' for entry in raw.split(b'\0') if entry}
    misplaced = {Path(name).parts[0] for name in entries} - UNIVERSAL - TARGETS
    if misplaced:
        raise ValueError('Non-universal root content: ' + ', '.join(sorted(misplaced)))
    for name in entries:
        if name.startswith('scripts/') and name not in SHARED_TOOLS:
            raise ValueError('Hardware-specific root tool: ' + name)
    selected = expected or (branch if branch in TARGETS else None)
    for target, record in records.items():
        directory = root / record['directory']
        if record['directory'] != target or directory.is_symlink() or directory.resolve().parent != root.resolve():
            raise ValueError('Project must be a direct root child with its matching name')
        tracked = {name: skipped for name, skipped in entries.items() if name.startswith(target + '/')}
        if not tracked:
            raise ValueError('Missing tracked project: ' + target)
        if (directory / 'project.json').is_file():
            validate_project(directory, target)
        elif target == selected or not all(tracked.values()):
            raise ValueError('Project missing from checkout or selected outside sparse view: ' + target + '; use git sparse-checkout add ' + target)
    for name in ('AGENTS.md', 'HANDOFF.md', 'PROGRESS.md', 'Makefile', 'LICENSE'):
        if not (root / name).is_file():
            raise ValueError('Missing common root requirement: ' + name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--expected-target', choices=sorted(TARGETS))
    parser.add_argument('--branch', default='')
    parser.add_argument('--base-branch', default='')
    parser.add_argument('--head-branch', default='')
    parser.add_argument('--base-ref', default='')
    parser.add_argument('--head-ref', default='')
    parser.add_argument('--integration-ref', default='')
    parser.add_argument('--event', default='')
    parser.add_argument('--ci-targets', action='store_true')
    args = parser.parse_args()
    branch = args.branch or subprocess.run(['git', 'symbolic-ref', '--quiet', '--short', 'HEAD'], capture_output=True, text=True).stdout.strip()
    if args.ci_targets:
      known_refs = has_commit(ROOT, args.base_ref) and has_commit(ROOT, args.head_ref)
      changed = changed_since_base(ROOT, args.base_ref, args.head_ref) if known_refs else None
      targets = ci_targets_for_event(args.event, branch, args.base_branch, args.head_branch, changed)
      print(json.dumps({'target': targets}))
      return
    changed = changed_since_base(ROOT, args.base_ref, args.head_ref) if args.base_ref and args.head_ref else None
    validate_pr(args.base_branch, args.head_branch, changed)
    if args.integration_ref and branch in TARGETS and not args.base_branch:
        validate_pr('dssmm', branch, changed_since_base(ROOT, args.integration_ref, 'HEAD'))
    validate_layout(ROOT, args.expected_target, branch)
    print('Shared tracked layout, sparse view, hardware identity and PR scope checks passed.')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, KeyError, FileNotFoundError) as error:
        raise SystemExit(str(error))
