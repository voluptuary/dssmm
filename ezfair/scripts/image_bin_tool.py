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

ASSET_SIZE = 1074848
LX16_OFFSET = 0x95000
LX16_SIZE = 0x716A0
LX16_SHA256 = "f2416cacb492792bb2c56a7df864b88c7b2f0069c83cda7eea6c74cd00037f67"
UPSTREAM_IMAGE_SHA256 = "a97a46124faf5a73dda597c1d047ac1b1e020fee22b6431d1d8ce326a778c101"

# Regions inside image.bin, offset relative to image.bin start.
# Sizes are in bytes. Image regions are GBA 15-bit BGR555 little-endian.
REGIONS = [
    {"name": "Chinese_manual", "offset": 0x00000, "size": 9800, "kind": "raw"},
    {"name": "English_manual", "offset": 0x02648, "size": 9800, "kind": "raw"},
    {"name": "splash", "offset": 0x04C90, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "NOR", "offset": 0x17890, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "SD", "offset": 0x2A490, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "SET", "offset": 0x3D090, "size": 76800, "kind": "image", "w": 240, "h": 160},
    {"name": "HELP", "offset": 0x4FC90, "size": 153600, "kind": "raw"},  # two 240x160 screens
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


def encode_image(path: Path, w: int, h: int) -> bytes:
    from PIL import Image
    im = Image.open(path).convert('RGB')
    if im.size != (w, h):
        raise ValueError(f'{path}: expected {w}x{h}, got {im.size[0]}x{im.size[1]}')
    out = bytearray(w * h * 2)
    for i, (r, g, b) in enumerate(im.getdata()):
        struct.pack_into('<H', out, i * 2, rgb_to_bgr555(r, g, b))
    return bytes(out)


def find_upstream(override: str | None) -> Path:
    candidates = [override,
        str(Path(__file__).resolve().parents[1] / '.upstream/image.bin'),
        '/tmp/dssmm-ezairkernel-upstream/image.bin',
        '/tmp/opencode/ezair-upstream/image.bin']
    for c in candidates:
        if c and Path(c).is_file():
            return Path(c)
    raise FileNotFoundError('pinned upstream image.bin not found; pass --upstream')


def load_upstream(path: Path) -> bytes:
    data = path.read_bytes()
    if len(data) != ASSET_SIZE:
        raise ValueError(f'upstream image size {len(data)} != {ASSET_SIZE}')
    if hashlib.sha256(data).hexdigest() != UPSTREAM_IMAGE_SHA256:
        raise ValueError('upstream image.bin SHA-256 mismatch')
    return data


def verify_image(data: bytes) -> None:
    if len(data) != ASSET_SIZE:
        raise ValueError(f'size {len(data)} != {ASSET_SIZE}')
    lx = data[LX16_OFFSET:LX16_OFFSET + LX16_SIZE]
    if hashlib.sha256(lx).hexdigest() != LX16_SHA256:
        raise ValueError('LX16 tail SHA-256 mismatch - FPGA payload corrupted')
    # check region boundaries
    covered = bytearray(ASSET_SIZE)
    for r in REGIONS:
        end = r['offset'] + r['size']
        if end > ASSET_SIZE:
            raise ValueError(f'{r["name"]} extends past image end')
        for i in range(r['offset'], end):
            if covered[i]:
                raise ValueError(f'overlapping region at {i}')
            covered[i] = 1


def cmd_extract(args):
    upstream = load_upstream(find_upstream(args.upstream))
    src = Path(args.image).read_bytes() if args.image else upstream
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
    upstream = load_upstream(find_upstream(args.upstream))
    srcdir = Path(args.dir)
    manifest = json.loads((srcdir / 'manifest.json').read_text())
    out_img = bytearray(upstream)  # start from upstream for safety
    # zero UI region, keep LX16
    for i in range(0, LX16_OFFSET):
        out_img[i] = 0
    for r in REGIONS:
        if r['name'] == 'LX16':
            # always from verified upstream
            out_img[r['offset']:r['offset']+r['size']] = upstream[r['offset']:r['offset']+r['size']]
            continue
        fn = srcdir / (f"{r['name']}.png" if r['kind'] == 'image' else f"{r['name']}.bin")
        if not fn.exists():
            raise FileNotFoundError(f'missing {fn}')
        data = encode_image(fn, r['w'], r['h']) if r['kind'] == 'image' else fn.read_bytes()
        if len(data) != r['size']:
            raise ValueError(f'{fn}: size {len(data)} != {r["size"]}')
        out_img[r['offset']:r['offset']+r['size']] = data
    verify_image(bytes(out_img))
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_bytes(out_img)
    print(f'built {args.out} ({len(out_img)} bytes, sha256={hashlib.sha256(out_img).hexdigest()})')


def cmd_verify(args):
    data = Path(args.image).read_bytes()
    verify_image(data)
    print(f'OK: {args.image} size={len(data)} lx16={LX16_SHA256[:12]}...')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    s = p.add_subparsers(dest='cmd', required=True)
    e = s.add_parser('extract', help='extract image.bin regions into editable files')
    e.add_argument('--image', help='image.bin to extract (default: pinned upstream)')
    e.add_argument('--upstream', help='pinned upstream image.bin for verification/LX16')
    e.add_argument('--out', required=True)
    e.set_defaults(fn=cmd_extract)
    b = s.add_parser('build', help='build image.bin from extracted/edited files')
    b.add_argument('--dir', required=True)
    b.add_argument('--upstream', help='pinned upstream image.bin for LX16 tail')
    b.add_argument('--out', required=True)
    b.set_defaults(fn=cmd_build)
    v = s.add_parser('verify', help='verify image.bin size and LX16 tail')
    v.add_argument('image')
    v.set_defaults(fn=cmd_verify)
    args = p.parse_args()
    args.fn(args)


if __name__ == '__main__':
    main()
