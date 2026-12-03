#!/usr/bin/env python3
"""Assemble an AIR update using the layout of the pinned upstream linker."""
import argparse
import hashlib
from pathlib import Path
import tempfile
from urllib.request import urlopen

from verify_air_payload import ASSET_OFFSET, validate


UPSTREAM_COMMIT = "ceab997cce40f87d99e03dd807818520c577b00a"
ASSET_URL = f"https://raw.githubusercontent.com/ezflash-team/ezairkernel/{UPSTREAM_COMMIT}/image.bin"
ASSET_SIZE = 1074848
LX16_OFFSET = 0x95000
LX16_SIZE = 0x716A0
LX16_SHA256 = "f2416cacb492792bb2c56a7df864b88c7b2f0069c83cda7eea6c74cd00037f67"
UPSTREAM_IMAGE_SHA256 = "a97a46124faf5a73dda597c1d047ac1b1e020fee22b6431d1d8ce326a778c101"


def verify_asset(assets):
    if len(assets) != ASSET_SIZE:
        raise ValueError(f"image.bin size {len(assets)} != {ASSET_SIZE}")
    lx = assets[LX16_OFFSET:LX16_OFFSET + LX16_SIZE]
    if hashlib.sha256(lx).hexdigest() != LX16_SHA256:
        raise ValueError("image.bin LX16/FPGA tail does not match the pinned upstream asset")


def assemble(payload, assets):
    validate(payload)
    verify_asset(assets)
    return payload.ljust(ASSET_OFFSET, b"\0") + assets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("payload", type=Path)
    parser.add_argument("output", type=Path)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--assets", type=Path, help="image.bin (custom UI allowed; LX16/FPGA tail must match pinned upstream)")
    source.add_argument("--fetch", action="store_true", help="download and verify the pinned image")
    args = parser.parse_args()

    temporary = None
    try:
        if args.output.resolve() in {p.resolve() for p in (args.payload, args.assets) if p}:
            raise ValueError("output must differ from the input paths")
        if args.fetch:
            with urlopen(ASSET_URL, timeout=30) as response:
                assets = response.read(ASSET_SIZE + 1)
        else:
            assets = args.assets.read_bytes()
        update = assemble(args.payload.read_bytes(), assets)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as file:
            temporary = Path(file.name)
            file.write(update)
        temporary.replace(args.output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"AIR packaging failed: {error}\n")
    finally:
        if temporary:
            temporary.unlink(missing_ok=True)
    print(f"{args.output}: {len(update)} bytes, SHA-256 {hashlib.sha256(update).hexdigest()}")


if __name__ == "__main__":
    main()
