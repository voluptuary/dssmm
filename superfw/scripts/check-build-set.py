#!/usr/bin/env python3
"""Validate board identity, source provenance and integrity of SuperFW images."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from firmware_limits import LIMITS, check_image, require

ROOT = Path(__file__).resolve().parents[1]
def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("boards", metavar="BOARD", nargs="*")
    parser.add_argument("--working-tree", action="store_true",
                        help="accept a local dirty build from the current commit")
    args = parser.parse_args()
    if any(board not in LIMITS for board in args.boards):
        parser.error("boards must be sd, lite or chis")
    records = []
    try:
        for board in args.boards or LIMITS:
            folder = ROOT / "build" / board
            record = json.loads((folder / "build-info.json").read_text())
            image = (folder / "superfw.fw").read_bytes()
            for field, value in check_image(board, image).items():
                require(record[field] == value, board, f"wrong manifest {field}")
            require(record["board"] == board, board, "wrong manifest board")
            if args.working_tree:
                require(record["source_commit"] == git("rev-parse", "HEAD"), board, "stale build")
            else:
                require(record["source_dirty"] is False, board, "modified source build")
            require(hashlib.sha256(image).hexdigest() == record["firmware_sha256"],
                    board, "image hash mismatch")
            require(int(git("rev-list", "--count", record["source_commit"])) == record["dssmm_build"],
                    board, "build number does not match commit")
            records.append(record)
        for field in ("source_commit", "dssmm_build", "source_tree_sha256"):
            if len({record[field] for record in records}) != 1:
                raise ValueError(f"mixed candidate {field}")
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"SuperFW package check failed: {error}\n")
    print(json.dumps({"validation": "candidate identity and integrity passed; hardware not qualified",
                      "build": records[0]["dssmm_build"], "boards": records}, indent=2))


if __name__ == "__main__":
    main()
