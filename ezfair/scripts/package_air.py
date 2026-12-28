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
LOCAL_UPSTREAM = Path(__file__).resolve().parents[1] / ".upstream/image.bin"
ASSET_SIZE = 1074848
LX16_OFFSET = 0x95000
LX16_SIZE = 0x716A0
LX16_SHA256 = "f2416cacb492792bb2c56a7df864b88c7b2f0069c83cda7eea6c74cd00037f67"
UPSTREAM_IMAGE_SHA256 = "a97a46124faf5a73dda597c1d047ac1b1e020fee22b6431d1d8ce326a778c101"
INFO_LOGO_OFFSET = 0x02648  # Unused stock English manual slot.
INFO_LOGO_FILE = Path(__file__).resolve().parents[1] / "images/info-logos.idx"


def verify_asset(assets):
    if len(assets) != ASSET_SIZE:
        raise ValueError(f"image.bin size {len(assets)} != {ASSET_SIZE}")
    lx = assets[LX16_OFFSET:LX16_OFFSET + LX16_SIZE]
    if hashlib.sha256(lx).hexdigest() != LX16_SHA256:
        raise ValueError("image.bin LX16/FPGA tail does not match the pinned upstream asset")


def with_info_logos(assets):
    logos = INFO_LOGO_FILE.read_bytes()
    if len(logos) != 4 + 256 * 2 + 2 * 128 * 24 or not logos.startswith(b"EZL1"):
        raise ValueError("invalid AIR Info logos")
    return assets[:INFO_LOGO_OFFSET] + logos + assets[INFO_LOGO_OFFSET + len(logos):]


def assemble(payload, assets):
    validate(payload)
    verify_asset(assets)
    return payload.ljust(ASSET_OFFSET, b"\0") + with_info_logos(assets)


def read_upstream(path):
    if path is None:
        if not LOCAL_UPSTREAM.exists():
            with urlopen(ASSET_URL, timeout=30) as response:
                data = response.read(ASSET_SIZE + 1)
        else:
            data = LOCAL_UPSTREAM.read_bytes()
    else:
        data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != UPSTREAM_IMAGE_SHA256:
        raise ValueError("upstream image.bin SHA-256 mismatch")
    verify_asset(data)
    return data


def write_atomic(output, data):
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as file:
            temporary = Path(file.name)
            file.write(data)
        temporary.replace(output)
    finally:
        if temporary:
            temporary.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("payload", type=Path)
    parser.add_argument("output", type=Path)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--assets", type=Path, help="image.bin (custom UI allowed; LX16/FPGA tail must match pinned upstream)")
    source.add_argument("--fetch", action="store_true", help="download and verify the pinned image")
    source.add_argument("--dssmm", action="store_true", help="build the DSSMM AIR theme on the pinned image")
    parser.add_argument("--upstream", type=Path, help="local pinned base for --dssmm or --fetch")
    args = parser.parse_args()

    if args.assets and args.upstream:
        parser.error("--upstream cannot be combined with --assets")
    inputs = (args.payload, args.assets or args.upstream or LOCAL_UPSTREAM)
    try:
        if args.output.resolve() in {path.resolve() for path in inputs}:
            raise ValueError("output must differ from the input paths")
        if args.assets:
            assets = args.assets.read_bytes()
        else:
            assets = read_upstream(args.upstream)
            if args.dssmm:
                from air_theme import apply_theme
                assets = apply_theme(assets)
        update = assemble(args.payload.read_bytes(), assets)
        write_atomic(args.output, update)
    except (OSError, ValueError) as error:
        parser.exit(1, f"AIR packaging failed: {error}\n")
    print(f"{args.output}: {len(update)} bytes, SHA-256 {hashlib.sha256(update).hexdigest()}")


if __name__ == "__main__":
    main()
