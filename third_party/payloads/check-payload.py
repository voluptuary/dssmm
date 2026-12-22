#!/usr/bin/env python3
"""Fail when a staged payload does not match its pinned source tree.

Version strings are not enough: a plugin can stay at the same upstream
version while its code changes. manifest.json pins each payload's sha256
together with a fingerprint of the vendored source it was captured from.
Usage: check-payload.py <plugin> <vendor-dir> <payload>
"""
import hashlib
import json
import sys
from pathlib import Path

plugin, vendor, payload = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
manifest = json.loads(Path(__file__).with_name('manifest.json').read_text())
record = manifest.get(plugin)
if not record:
    sys.exit(f'no payload manifest record for {plugin}')


def tree_hash(root):
    files = []
    for f in root.rglob('*'):
        if not f.is_file():
            continue
        rel = f.relative_to(root).as_posix()
        if (rel == 'UPSTREAM.md' or rel.startswith('LICENSES/') or
                Path(rel).name.startswith('LICENSE') or rel.endswith('.md')):
            continue
        files.append((rel, hashlib.sha256(f.read_bytes()).hexdigest()))
    h = hashlib.sha256()
    for rel, digest in sorted(files):
        h.update(rel.encode() + b'\0' + digest.encode() + b'\n')
    return h.hexdigest()


actual_payload = hashlib.sha256(payload.read_bytes()).hexdigest()
if actual_payload != record['payload_sha256']:
    sys.exit(f'{plugin} payload sha256 {actual_payload} != pinned {record["payload_sha256"]}')
actual_tree = tree_hash(vendor)
if actual_tree != record['source_tree_sha256']:
    sys.exit(f'{plugin} source tree changed ({actual_tree[:12]}) since the payload was '
             f'captured ({record["source_tree_sha256"][:12]}); refresh the payload '
             f'from pogo.gba and update manifest.json')
