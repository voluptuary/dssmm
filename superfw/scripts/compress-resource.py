#!/usr/bin/env python3
"""Reuse exact UPKR outputs keyed by executable, level and input bytes."""
import argparse
from contextlib import nullcontext
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").digest()


def run(compressor, *arguments):
    subprocess.run([str(compressor), *map(str, arguments)], check=True)


def copy_seed(compressor, level, original, packed):
    # Only the checked-in SuperFW encoder and its pinned font inputs
    # participate. Every use still compares decompressed bytes.
    project = Path(__file__).resolve().parents[1]
    if compressor != project / "upkr.elf" or level != 9:
        return False
    seed_dir = project / "res/upkr-seeds"
    manifest = json.loads((seed_dir / "manifest.json").read_text())
    if digest(project / "tools/upkr.cc").hex() != manifest["encoder_source_sha256"]:
        return False
    for seed in manifest["assets"]:
        if seed["level"] == level and seed["input_sha256"] == original.hex():
            source = seed_dir / seed["file"]
            if digest(source).hex() != seed["packed_sha256"]:
                raise ValueError(f"Corrupted UPKR seed: {source}")
            shutil.copyfile(source, packed)
            return True
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compressor", type=Path)
    parser.add_argument("level", type=int, choices=range(1, 16))
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    compressor = args.compressor.resolve()
    original = digest(args.source)
    cache = None
    lock = nullcontext()
    if not os.environ.get("DSSMM_UPKR_NO_CACHE"):
        base = Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
        cache = Path(os.environ.get("DSSMM_UPKR_CACHE") or base / "dssmm" / "upkr")
        cache.mkdir(parents=True, exist_ok=True)
        key = hashlib.sha256(digest(compressor) + bytes([args.level]) + original).hexdigest()
        entry = cache / f"{key}.upkr"
        lock = (cache / f"{key}.lock").open("a")

    with lock as handle, TemporaryDirectory(dir=args.output.parent) as scratch:
        if handle:
            fcntl.flock(handle, fcntl.LOCK_EX)
        packed = Path(scratch) / "packed"
        decoded = Path(scratch) / "decoded"
        if cache and entry.is_file():
            shutil.copyfile(entry, packed)
            check = subprocess.run([str(compressor), "-d", str(packed), str(decoded)],
                                   capture_output=True)
            if check.returncode == 0 and digest(decoded) == original:
                print(f"UPKR cache hit: {args.source} (level {args.level})", flush=True)
                packed.replace(args.output)
                return

        seeded = cache and copy_seed(compressor, args.level, original, packed)
        if not seeded:
            run(compressor, "-l", args.level, args.source, packed)
        run(compressor, "-d", packed, decoded)
        if digest(decoded) != original:
            raise ValueError(f"UPKR round trip failed: {args.source}")
        if seeded:
            print(f"UPKR verified font seed: {args.source} (level {args.level})", flush=True)
        if cache:
            with TemporaryDirectory(dir=cache) as publish:
                pending = Path(publish) / "packed"
                shutil.copyfile(packed, pending)
                pending.replace(entry)
        packed.replace(args.output)


if __name__ == "__main__":
    main()
