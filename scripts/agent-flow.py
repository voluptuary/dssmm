#!/usr/bin/env python3
"""Token-efficient front end for the documented DSSMM branch workflow.

This helper does not replace any verifier or policy check. It batches the
standard checks and refuses branch, path or Git-state mistakes before commit,
push, merge and sync. Releases and hardware claims remain manual.
"""
import argparse
import json
from pathlib import Path
import os
import subprocess
import sys

SCRIPT_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPT_ROOT))
from project_policy import TARGETS, changed_since_base, validate_pr  # noqa: E402

SHARED_DOC_TOOLS = {
    'Makefile',
    '.github/workflows/kernel.yml',
    'scripts/agent-flow.py',
    'scripts/check-doc-pointers.py',
    'scripts/project_policy.py',
    'tests/test-agent-flow.py',
    'tests/test-doc-pointers.py',
}


class FlowError(RuntimeError):
    pass


def git(root, *args, check=True):
    process = subprocess.run(['git', '-C', str(root), *args], text=True,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if check and process.returncode:
        raise FlowError('git ' + ' '.join(args) + ' failed: ' + process.stderr.strip())
    return process.stdout.strip()


def branch(root):
    return git(root, 'symbolic-ref', '--quiet', '--short', 'HEAD', check=False)


def head(root, ref='HEAD'):
    return git(root, 'rev-parse', '--short', ref)


def changed_paths(root):
    paths = set()
    for args in (('diff', '--name-only', '--no-renames', 'HEAD', '--'),
                 ('diff', '--cached', '--name-only', '--no-renames', '--')):
        paths.update(line for line in git(root, *args).splitlines() if line)
    status = git(root, 'status', '--porcelain', '--untracked-files=all')
    for line in status.splitlines():
        if line.startswith('?? '):
            paths.add(line[3:])
    return sorted(paths)


def require_clean(root):
    if changed_paths(root):
        raise FlowError('worktree has uncommitted changes; commit or preserve them first')


def require_branch(root, expected):
    actual = branch(root)
    if actual != expected:
        raise FlowError('expected branch %s, found %s' % (expected, actual or 'detached HEAD'))


def validate_scope(paths, scope):
    """Check that all changed paths belong to the requested commit scope."""
    if not paths:
        raise FlowError('no changes to commit')
    if scope in TARGETS:
        foreign = [path for path in paths if not path.startswith(scope + '/')]
        if foreign:
            raise FlowError('hardware commit would touch paths outside %s/: %s'
                            % (scope, ', '.join(foreign[:8])))
    elif scope == 'root':
        foreign = [path for path in paths if path.split('/', 1)[0] in TARGETS]
        if foreign:
            raise FlowError('root commit would touch hardware projects: ' + ', '.join(foreign[:8]))
    elif scope == 'docs':
        def allowed(path):
            parts = path.split('/')
            return (path.endswith('.md') or path.startswith('docs/')
                    or (len(parts) > 2 and parts[0] in TARGETS
                        and parts[1] == 'docs')
                    or path in SHARED_DOC_TOOLS)

        foreign = [path for path in paths if not allowed(path)]
        if foreign:
            raise FlowError('docs commit would touch non-documentation paths: ' + ', '.join(foreign[:8]))
    else:
        raise FlowError('commit scope must be root, docs or one of ' + ', '.join(sorted(TARGETS)))


def run_script(root, name, *args, env=None):
    result = subprocess.run([sys.executable, str(root / 'scripts' / name), *args],
                            cwd=str(root), env=env)
    if result.returncode:
        raise FlowError(name + ' failed with exit ' + str(result.returncode))


def command_status(root, _args):
    current = branch(root)
    git(root, 'fetch', '--quiet', 'origin', check=False)
    remote = git(root, 'ls-remote', '--quiet', 'origin',
                 'refs/heads/' + current, check=False).split()
    counts = git(root, 'rev-list', '--left-right', '--count',
                 'origin/' + current + '...HEAD', check=False).split()
    print(json.dumps({
        'branch': current,
        'head': head(root),
        'origin_head': remote[0][:7] if remote else None,
        'behind_ahead': [int(counts[0]), int(counts[1])] if len(counts) == 2 else None,
        'dirty_paths': changed_paths(root),
    }, indent=2))


def command_verify(root, args):
    require_branch(root, args.target)
    require_clean(root)
    env = os.environ.copy()
    if args.release:
        if args.target != 'superfw':
            raise FlowError('--release is only defined for superfw')
        env['DSSMM_ARM_IGM'] = '1'
    run_script(root, 'check-doc-pointers.py')
    run_script(root, 'project_policy.py')
    run_script(root, '../tests/test-project-isolation.py')
    run_script(root, '../tests/test-project-merges.py')
    run_script(root, '../tests/test-doc-pointers.py')
    run_script(root, '../tests/test-agent-flow.py')
    result = subprocess.run(
        [sys.executable, str(root / 'scripts' / 'project.py'), 'verify', args.target],
        cwd=str(root), env=env)
    if result.returncode:
        raise FlowError('verify-' + args.target + ' failed with exit ' + str(result.returncode))
    print('agent-flow: verify %s PASS (%s)' % (args.target, head(root)))


def command_commit(root, args):
    if args.scope in ('root', 'docs'):
        require_branch(root, 'dssmm')
    else:
        require_branch(root, args.scope)
    paths = changed_paths(root)
    validate_scope(paths, args.scope)
    run_script(root, 'check-doc-pointers.py')
    git(root, 'diff', '--check', 'HEAD', '--', check=True)
    git(root, 'add', '-A', '--', *paths)
    git(root, 'diff', '--cached', '--check')
    git(root, 'commit', '-m', args.message)
    print('agent-flow: committed %s on %s (%s)' % (args.scope, branch(root), head(root)))


def command_push(root, args):
    target = args.branch or branch(root)
    if target not in {'dssmm'} | TARGETS:
        raise FlowError('push only supports dssmm or a hardware lane')
    require_branch(root, target)
    require_clean(root)
    git(root, 'fetch', '--quiet', 'origin')
    counts = git(root, 'rev-list', '--left-right', '--count',
                 'origin/' + target + '...HEAD').split()
    behind, ahead = (int(value) for value in counts)
    if behind:
        raise FlowError('origin/%s has %d commit(s) not in HEAD; merge before pushing' % (target, behind))
    if not ahead:
        raise FlowError('no commits to push to origin/' + target)
    git(root, 'push', 'origin', 'HEAD:refs/heads/' + target)
    remote = git(root, 'ls-remote', '--exit-code', 'origin', 'refs/heads/' + target).split()[0]
    if remote != git(root, 'rev-parse', 'HEAD'):
        raise FlowError('remote branch does not match local HEAD after push')
    print('agent-flow: pushed %s to %s' % (target, remote[:7]))


def command_merge(root, args):
    require_branch(root, 'dssmm')
    require_clean(root)
    git(root, 'fetch', '--quiet', 'origin')
    changed = changed_since_base(root, 'origin/dssmm', 'origin/' + args.lane)
    validate_pr('dssmm', args.lane, changed)
    run_script(root, 'check-doc-pointers.py')
    git(root, 'merge', '--no-ff', '--no-edit', 'origin/' + args.lane)
    run_script(root, 'check-doc-pointers.py')
    print('agent-flow: merged %s into dssmm (%s)' % (args.lane, head(root)))
    if args.push:
        command_push(root, argparse.Namespace(branch='dssmm'))


def command_sync(root, args):
    target = args.branch or branch(root)
    if target not in TARGETS:
        raise FlowError('sync only supports a hardware lane')
    require_branch(root, target)
    require_clean(root)
    git(root, 'fetch', '--quiet', 'origin')
    ancestor = subprocess.run(
        ['git', '-C', str(root), 'merge-base', '--is-ancestor', 'HEAD', 'origin/dssmm'],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if ancestor.returncode:
        raise FlowError('HEAD is not an ancestor of origin/dssmm; do not reset or force-push')
    git(root, 'merge', '--ff-only', 'origin/dssmm')
    run_script(root, 'check-doc-pointers.py')
    print('agent-flow: synced dssmm into %s (%s)' % (target, head(root)))
    if args.push:
        command_push(root, argparse.Namespace(branch=target))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', default=str(SCRIPT_ROOT.parent),
                        help='repository root (default: this checkout)')
    commands = parser.add_subparsers(dest='command', required=True)

    status = commands.add_parser('status', help='compact branch, remote and dirty summary')
    status.set_defaults(run=command_status)

    verify = commands.add_parser('verify', help='standard checks plus one lane verifier')
    verify.add_argument('target', choices=sorted(TARGETS))
    verify.add_argument('--release', action='store_true',
                        help='SuperFW: include native ARM in-game-menu replay')
    verify.set_defaults(run=command_verify)

    commit = commands.add_parser('commit', help='commit with branch and path safety checks')
    commit.add_argument('scope', help='root, docs or hardware lane')
    commit.add_argument('message')
    commit.set_defaults(run=command_commit)

    push = commands.add_parser('push', help='fast-forward-only push with remote verification')
    push.add_argument('branch', nargs='?', help='dssmm or hardware lane (default: current)')
    push.set_defaults(run=command_push)

    merge = commands.add_parser('merge', help='merge a hardware lane into dssmm with scope checks')
    merge.add_argument('lane', choices=sorted(TARGETS))
    merge.add_argument('--push', action='store_true')
    merge.set_defaults(run=command_merge)

    sync = commands.add_parser('sync', help='fast-forward dssmm into a hardware lane')
    sync.add_argument('branch', nargs='?', choices=sorted(TARGETS),
                      help='hardware lane (default: current)')
    sync.add_argument('--push', action='store_true')
    sync.set_defaults(run=command_sync)

    args = parser.parse_args()
    root = Path(args.root).resolve()
    if not (root / '.git').exists():
        raise FlowError('--root must point at a Git checkout')
    try:
        args.run(root, args)
    except FlowError as error:
        raise SystemExit('agent-flow: ' + str(error))


if __name__ == '__main__':
    main()
