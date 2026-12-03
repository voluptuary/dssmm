#!/usr/bin/env python3
"""Build, extract and verify the AIR image.bin asset segment.

The AIR update package layout is [payload][padding to 0x100000][image.bin].
image.bin contains UI assets at fixed offsets referenced by ez_define.h and
an LX16/FPGA tail at 0x95000. This tool preserves that tail byte-identically
from the pinned upstream image while allowing the UI region to be rebuilt
from editable files.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

from package_air import (
    ASSET_SIZE, LOCAL_UPSTREAM, LX16_OFFSET, LX16_SIZE, LX16_SHA256,
    read_upstream, verify_asset, write_atomic,
)

# Regions inside image.bin, offset relative to image.bin start.
# Sizes are in bytes. Image regions are GBA 15-bit BGR555 little-endian.
REGIONS = [
    {"name": "Chinese_manual", "offset": 0x00000, "size": 9800, "kind": "image", "w": 70, "h": 70},
    {"name": "English_manual", "offset": 0x02648, "size": 9800, "kind": "image", "w": 70, "h": 70},
    {"name": "splash", "offset": 0x04C90, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "NOR", "offset": 0x17890, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "SD", "offset": 0x2A490, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "SET", "offset": 0x3D090, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "HELP", "offset": 0x4FC90, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "help_reserved", "offset": 0x62890, "size": 76800, "kind": "raw"},
    {"name": "RECENTLY", "offset": 0x75490, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "NOTFOUND", "offset": 0x88090, "size": 19200, "kind": "image", "w": 120, "h": 80},
    {"name": "icon_gba", "offset": 0x8CB90, "size": 448, "kind": "image", "w": 16, "h": 14},
    {"name": "icon_folder", "offset": 0x8CD50, "size": 448, "kind": "image", "w": 16, "h": 14},
    {"name": "icon_other", "offset": 0x8CF10, "size": 448, "kind": "image", "w": 16, "h": 14},
    {"name": "icon_FC", "offset": 0x8D0D0, "size": 448, "kind": "image", "w": 16, "h": 14},
    {"name": "icon_GB", "offset": 0x8D290, "size": 448, "kind": "image", "w": 16, "h": 14},
    {"name": "icon_nor", "offset": 0x8D450, "size": 448, "kind": "image", "w": 16, "h": 14},
    {"name": "MENU", "offset": 0x8D610, "size": 28160, "kind": "image", "w": 128, "h": 110},
    {"name": "colors", "offset": 0x94410, "size": 32, "kind": "raw"},
    {"name": "gap_tail_ui", "offset": 0x94430, "size": LX16_OFFSET - 0x94430, "kind": "raw"},
    {"name": "LX16", "offset": LX16_OFFSET, "size": LX16_SIZE, "kind": "raw"},
]

COLOR_NAMES = [
    ("gl_color_text", 0x94410),
    ("gl_color_selectBG_sd", 0x94412),
    ("gl_color_selectBG_nor", 0x94414),
    ("gl_color_cheat_black", 0x94416),
    ("gl_color_MENU_btn", 0x9441C),
    ("gl_color_selected", 0x9441E),
    ("gl_color_cheat_count", 0x94420),
    ("gl_color_NORFULL", 0x94422),
    ("gl_color_btn_clean", 0x94424),
]


def bgr555_to_rgb(v: int) -> tuple[int, int, int]:
    r = (v & 0x1F) << 3; r |= r >> 5
    g = ((v >> 5) & 0x1F) << 3; g |= g >> 5
    b = ((v >> 10) & 0x1F) << 3; b |= b >> 5
    return r, g, b


def rgb_to_bgr555(r: int, g: int, b: int) -> int:
    return ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)


def decode_image(data: bytes, w: int, h: int):
    from PIL import Image
    px = [bgr555_to_rgb(struct.unpack_from('<H', data, i * 2)[0]) for i in range(w * h)]
    im = Image.new('RGB', (w, h))
    im.putdata(px)
    return im


def encode_image(image) -> bytes:
    return b"".join(struct.pack("<H", rgb_to_bgr555(*pixel)) for pixel in image.getdata())


def verify_image(data: bytes) -> None:
    verify_asset(data)
    end = 0
    for region in REGIONS:
        if region["offset"] != end:
            raise ValueError(f'{region["name"]}: unexpected start at {region["offset"]:#x}')
        if region["kind"] == "image" and region["size"] != 2 * region["w"] * region["h"]:
            raise ValueError(f'{region["name"]}: dimensions do not match region size')
        end += region["size"]
    if end != ASSET_SIZE:
        raise ValueError("region sizes do not match image size")


def cmd_extract(args):
    src = Path(args.image).read_bytes() if args.image else read_upstream(args.upstream)
    verify_image(src)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    manifest = {'source_sha256': hashlib.sha256(src).hexdigest(), 'regions': []}
    for r in REGIONS:
        chunk = src[r['offset']:r['offset'] + r['size']]
        entry = dict(r)
        if r['kind'] == 'image':
            fn = f"{r['name']}.png"
            decode_image(chunk, r['w'], r['h']).save(out / fn)
            # BGR555 display ignores bit 15, but an untouched export must
            # reconstruct the exact source words, including that bit.
            flags = bytes(value & 0x80 for value in chunk[1::2])
            flag_path = out / f"{r['name']}.bit15"
            flag_path.write_bytes(flags)
            entry['bit15'] = flag_path.name
            entry['file'] = fn
        else:
            fn = f"{r['name']}.bin"
            (out / fn).write_bytes(chunk)
            entry['file'] = fn
        manifest['regions'].append(entry)
    # also emit a friendly color map
    colors = {}
    for name, off in COLOR_NAMES:
        v = struct.unpack_from('<H', src, off)[0]
        colors[name] = {'offset': hex(off), 'bgr555': hex(v), 'rgb': bgr555_to_rgb(v)}
    (out / 'colors.json').write_text(json.dumps(colors, indent=2) + '\n')
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(f'extracted {len(REGIONS)} regions to {out}')


def cmd_build(args):
    from PIL import Image

    upstream = read_upstream(args.upstream)
    srcdir = Path(args.dir)
    output_path = Path(args.out)
    if output_path.resolve().is_relative_to(srcdir.resolve()):
        raise ValueError("output must be outside the extracted asset directory")
    if output_path.resolve() == (args.upstream or LOCAL_UPSTREAM).resolve():
        raise ValueError("output must differ from the pinned input image")
    out_img = bytearray(upstream)
    # Earlier exports stored both Help screens in HELP.bin, and the manuals
    # as raw bitmaps. Keep those edit directories usable.
    legacy_help = srcdir / "HELP.bin"
    if not (srcdir / "help_reserved.bin").exists() and legacy_help.exists():
        help_data = legacy_help.read_bytes()
        start, end = 0x4FC90, 0x75490
        if len(help_data) != end - start:
            raise ValueError(f"{legacy_help}: expected {end - start} bytes")
        out_img[start:end] = help_data
    else:
        legacy_help = None
    for region in REGIONS:
        name, offset, size = region["name"], region["offset"], region["size"]
        if name == "LX16" or (legacy_help and name in {"HELP", "help_reserved"}):
            continue
        path = srcdir / f"{name}.png"
        if region["kind"] == "image" and (path.exists() or name not in {"Chinese_manual", "English_manual"}):
            with Image.open(path) as image:
                expected = (region["w"], region["h"])
                if image.size != expected:
                    raise ValueError(f"{path}: expected dimensions {expected}, got {image.size}")
                data = bytearray(encode_image(image.convert("RGB")))
            flag_path = srcdir / f"{name}.bit15"
            if flag_path.exists():
                flags = flag_path.read_bytes()
                if len(flags) != size // 2 or set(flags) - {0, 0x80}:
                    raise ValueError(f"{flag_path}: invalid bit-15 data")
                data[1::2] = bytes(value | flag for value, flag in zip(data[1::2], flags))
        else:
            path = srcdir / f"{name}.bin"
            data = path.read_bytes()
        if len(data) != size:
            raise ValueError(f"{path}: size {len(data)} != {size}")
        out_img[offset:offset + size] = data

    color_path = srcdir / "colors.json"
    if color_path.exists():
        colors = json.loads(color_path.read_text())
        for name, offset in COLOR_NAMES:
            if name in colors:
                value = int(colors[name]["bgr555"], 16)
                if not 0 <= value <= 0xffff:
                    raise ValueError(f"{name}: invalid 16-bit color")
                struct.pack_into("<H", out_img, offset, value)

    verify_image(out_img)
    write_atomic(output_path, out_img)
    print(f"built {output_path} ({len(out_img)} bytes, sha256={hashlib.sha256(out_img).hexdigest()})")


def cmd_theme(args):
    from air_theme import apply_theme

    output = Path(args.out)
    if output.resolve() == (args.upstream or LOCAL_UPSTREAM).resolve():
        raise ValueError("output must differ from the pinned input image")
    data = apply_theme(read_upstream(args.upstream))
    verify_image(data)
    write_atomic(output, data)
    print(f"built {output} ({len(data)} bytes, sha256={hashlib.sha256(data).hexdigest()})")


def cmd_verify(args):
    data = Path(args.image).read_bytes()
    verify_image(data)
    print(f'OK: {args.image} size={len(data)} lx16={LX16_SHA256[:12]}...')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    s = p.add_subparsers(dest='cmd', required=True)
    e = s.add_parser('extract', help='extract image.bin regions into editable files')
    e.add_argument('--image', help='image.bin to extract (default: pinned upstream)')
    e.add_argument('--upstream', type=Path, help='pinned upstream image.bin for verification/LX16')
    e.add_argument('--out', required=True)
    e.set_defaults(fn=cmd_extract)
    b = s.add_parser('build', help='build image.bin from extracted/edited files')
    b.add_argument('--dir', required=True)
    b.add_argument('--upstream', type=Path, help='pinned upstream image.bin for LX16 tail')
    b.add_argument('--out', required=True)
    b.set_defaults(fn=cmd_build)
    t = s.add_parser('theme', help='generate the DSSMM skin on the pinned image')
    t.add_argument('--upstream', type=Path, help='local pinned upstream image.bin')
    t.add_argument('--out', required=True)
    t.set_defaults(fn=cmd_theme)
    v = s.add_parser('verify', help='verify image.bin size and LX16 tail')
    v.add_argument('image')
    v.set_defaults(fn=cmd_verify)
    args = p.parse_args()
    try:
        args.fn(args)
    except (OSError, ValueError, KeyError, TypeError) as error:
        p.exit(1, f"AIR image tool: {error}\n")


if __name__ == '__main__':
    main()
