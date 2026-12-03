#!/usr/bin/env python3
"""Validate agent-facing documentation pointers and current-state text.

Checks canonical manifest entries and headings, relative Markdown links and
fragments, path-like inline-code pointers in entrypoint docs, and explicit
current-state phrases. Archived history and generated site output are skipped.
A manifest can require current phrases and forbid stale "current" claims.
"""
from __future__ import annotations

import json
from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
LINK_RE = re.compile(r'!?\[[^\]]*\]\(([^)\n]+)\)')
CODE_RE = re.compile(r'`([^`\n]+)`')
PATH_RE = re.compile(
    r'^(?:\.{1,2}/)?(?:[\w@.-]+/)*[\w@.-]+(?:/|\.(?:md|json|py|sh|yml|yaml|txt|log|png|gif|zip|fw|gba|elf|sav|ppm|c|h))$')
SKIP_PARTS = {'history', '.site'}
GENERATED_MARKERS = ('<', '>', '*', '?', '[', ']', '~')


def is_skipped(path: Path) -> bool:
    return any(part in SKIP_PARTS for part in path.parts)


def markdown_files(root: Path) -> list[Path]:
    process = subprocess.run(['git', '-C', str(root), 'ls-files', '*.md'],
                             text=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    if process.returncode == 0 and process.stdout.strip():
        names = process.stdout.splitlines()
    else:
        names = [str(path.relative_to(root)) for path in root.rglob('*.md')]
    return [root / name for name in names if not is_skipped(Path(name))]


def tracked_paths(root: Path) -> set[str]:
    process = subprocess.run(['git', '-C', str(root), 'ls-files'],
                             text=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    if process.returncode == 0 and process.stdout.strip():
        return set(process.stdout.splitlines())
    return {str(path.relative_to(root)) for path in root.rglob('*') if path.is_file()}


def known_inline_path(token: str, tracked: set[str]) -> bool:
    if token in tracked:
        return True
    if token.endswith('/'):
        folder = token.rstrip('/')
        nested = '/' + folder + '/'
        return any(path == folder or path.startswith(token) or path.endswith('/' + folder)
                   or nested in path for path in tracked)
    suffix = '/' + token
    return any(path.endswith(suffix) for path in tracked)


def strip_markdown(text: str) -> str:
    text = re.sub(r'`([^`]+)`', r'\1', text)
    text = re.sub(r'\[([^\]]+)\]\([^)]+\)', r'\1', text)
    return re.sub(r'[*_]', '', text).strip()


def slug(text: str) -> str:
    text = strip_markdown(text).lower()
    text = re.sub(r'[^\w\- ]', '', text)
    return re.sub(r'\s+', '-', text.strip())


def headings(text: str) -> dict[str, int]:
    result: dict[str, int] = {}
    fence = False
    for number, line in enumerate(text.splitlines(), 1):
        if line.lstrip().startswith('```'):
            fence = not fence
            continue
        if fence:
            continue
        match = re.match(r'^#{1,6}\s+(.*?)\s*#*\s*$', line)
        if not match:
            continue
        key = slug(match.group(1))
        if not key:
            continue
        if key in result:
            suffix = 1
            while '%s-%d' % (key, suffix) in result:
                suffix += 1
            key = '%s-%d' % (key, suffix)
        result[key] = number
    return result


def load_manifest(root: Path) -> dict:
    manifest_path = root / 'docs' / 'pointers.json'
    if not manifest_path.is_file():
        raise SystemExit('missing documentation pointer manifest: ' + str(manifest_path.relative_to(root)))
    return json.loads(manifest_path.read_text())


def validate_manifest(root: Path, manifest: dict, issues: list[str]) -> None:
    for entry in manifest.get('entries', []):
        target = root / entry['path']
        if not target.is_file():
            issues.append('%s: missing canonical pointer target %s' % (entry['id'], entry['path']))
            continue
        wanted = slug(entry.get('heading', ''))
        if wanted and wanted not in headings(target.read_text(errors='replace')):
            issues.append('%s: missing heading %r in %s' % (entry['id'], entry['heading'], entry['path']))
    for name in manifest.get('entrypoint_docs', []):
        if not (root / name).is_file():
            issues.append('entrypoint_docs: missing ' + name)


def validate_required_text(root: Path, manifest: dict, issues: list[str]) -> None:
    for requirement in manifest.get('required_text', []):
        target = root / requirement['file']
        if not target.is_file():
            issues.append('required_text: missing ' + requirement['file'])
            continue
        text = target.read_text(errors='replace')
        for phrase in requirement.get('phrases', []):
            if phrase not in text:
                issues.append('%s: stale pointer; expected %r' % (requirement['file'], phrase))


def validate_forbidden_text(root: Path, manifest: dict, issues: list[str]) -> None:
    for requirement in manifest.get('forbidden_text', []):
        target = root / requirement['file']
        if not target.is_file():
            continue
        text = target.read_text(errors='replace')
        for phrase in requirement.get('phrases', []):
            if phrase in text:
                issues.append('%s: stale current claim; remove %r' % (requirement['file'], phrase))


def link_target(raw: str) -> str:
    value = raw.strip()
    if value.startswith('<'):
        return value[1:].split('>', 1)[0]
    return value.split()[0] if ' ' in value else value


def validate_link(root: Path, doc: Path, raw: str, line: int, issues: list[str]) -> None:
    target = link_target(raw)
    if re.match(r'^[a-z][a-z0-9+.-]*:', target, re.I) or target.startswith('//'):
        return
    path_part, fragment = target.split('#', 1) if '#' in target else (target, '')
    path_part = unquote(path_part.split('?', 1)[0])
    if not path_part:
        resolved = doc
    elif path_part.startswith('/'):
        resolved = root / path_part.lstrip('/')
    else:
        resolved = (doc.parent / path_part).resolve()
    if not resolved.exists():
        issues.append('%s:%d: broken link %s' % (doc.relative_to(root), line, raw))
        return
    if fragment and resolved.is_file() and resolved.suffix.lower() == '.md':
        key = slug(unquote(fragment))
        if key and key not in headings(resolved.read_text(errors='replace')):
            issues.append('%s:%d: broken heading link %s' % (doc.relative_to(root), line, raw))


def inline_candidates(root: Path, doc: Path, token: str) -> list[Path]:
    candidates = [(doc.parent / token).resolve()]
    candidates.append((root / token).resolve())
    parts = doc.relative_to(root).parts
    if parts and parts[0] in {'ezfomegade', 'ezfomega', 'ezfblue', 'ezfair', 'superfw'}:
        candidates.append((root / parts[0] / token).resolve())
    return candidates


def validate_inline_path(root: Path, doc: Path, token: str, line: int,
                         manifest: dict, tracked: set[str], issues: list[str]) -> None:
    if any(marker in token for marker in GENERATED_MARKERS) or ' ' in token:
        return
    if token.startswith(('/', '-', 'http', 'mailto')) or not PATH_RE.match(token):
        return
    for allowed in manifest.get('inline_path_allowlist', []):
        if token == allowed or (allowed.endswith('/') and token.startswith(allowed)):
            return
    if any(candidate.exists() for candidate in inline_candidates(root, doc, token)):
        return
    if known_inline_path(token, tracked):
        return
    issues.append('%s:%d: missing path pointer `%s`' % (doc.relative_to(root), line, token))


def validate_pointer_files(root: Path, manifest: dict, tracked: set[str], issues: list[str]) -> None:
    for name in manifest.get('entrypoint_docs', []):
        doc = root / name
        if not doc.is_file():
            continue
        lines = doc.read_text(errors='replace').splitlines()
        fence = False
        for number, line in enumerate(lines, 1):
            if line.lstrip().startswith('```'):
                fence = not fence
                continue
            if fence:
                continue
            for match in LINK_RE.finditer(line):
                validate_link(root, doc, match.group(1), number, issues)
            for match in CODE_RE.finditer(line):
                validate_inline_path(root, doc, match.group(1), number, manifest, tracked, issues)


def validate_all_links(root: Path, entrypoints: set[str], issues: list[str]) -> None:
    for doc in markdown_files(root):
        if doc.relative_to(root).as_posix() in entrypoints:
            continue
        for number, line in enumerate(doc.read_text(errors='replace').splitlines(), 1):
            for match in LINK_RE.finditer(line):
                validate_link(root, doc, match.group(1), number, issues)


def check(root: Path = ROOT) -> list[str]:
    manifest = load_manifest(root)
    issues: list[str] = []
    tracked = tracked_paths(root)
    validate_manifest(root, manifest, issues)
    validate_required_text(root, manifest, issues)
    validate_forbidden_text(root, manifest, issues)
    validate_pointer_files(root, manifest, tracked, issues)
    validate_all_links(root, set(manifest.get('entrypoint_docs', [])), issues)
    return sorted(set(issues))


def main() -> None:
    issues = check()
    if issues:
        print('doc-pointer check: FAIL (%d issue(s))' % len(issues))
        for issue in issues:
            print('  ' + issue)
        raise SystemExit(1)
    print('doc-pointer check: PASS (manifest, links, anchors, entrypoint paths and current state)')


if __name__ == '__main__':
    main()
