#!/usr/bin/env python3
"""Generate the synthetic test images for the image plugin host and
harness tests. Outputs into work/image-test/ by default (ignored);
regenerate any time with: python3 image/make-test-images.py [dir]"""
import binascii
import os
import struct
import sys
import zlib

from PIL import Image


def write_interlaced_png(path, im):
    """Manual Adam7 PNG (Pillow's save ignores interlace=1)."""
    w, h = im.size
    passes = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4),
              (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]
    raw = bytearray()
    px = im.load()
    for x0, y0, dx, dy in passes:
        y = y0
        while y < h:
            raw.append(0)  # filter: none
            x = x0
            while x < w:
                raw.extend(bytes(px[x, y]))
                x += dx
            y += dy

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", binascii.crc32(tag + data) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 1)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", ihdr))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw))))
        f.write(chunk(b"IEND", b""))


def quadrants(w, h):
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            if y < h // 2:
                px[x, y] = (255, 0, 0) if x < w // 2 else (0, 255, 0)
            else:
                px[x, y] = (0, 0, 255) if x < w // 2 else (255, 255, 0)
    return im


def gradient(w, h):
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = (x * 255 // (w - 1), y * 255 // (h - 1), 128)
    return im


def write_bmp_variant(path, bpp, comp, masks=None, dibsize=40, topdown=False):
    """Hand-written BMP variants Pillow won't emit (16-bit,
    BI_BITFIELDS, BITMAPV5HEADER, top-down) over the quad image."""
    import struct as _st

    W, H = 320, 240

    def quad_pixel(x, y):
        if y < H // 2:
            return (255, 0, 0) if x < W // 2 else (0, 255, 0)
        return (0, 0, 255) if x < W // 2 else (255, 255, 0)

    mask_bytes = _st.pack("<III", *masks) if (comp == 3 and dibsize == 40) else b""
    stride = ((W * bpp + 31) // 32) * 4
    rows = []
    ys = range(H) if topdown else range(H - 1, -1, -1)
    for y in ys:
        row = bytearray()
        for x in range(W):
            r, g, b = quad_pixel(x, y)
            if bpp == 24:
                row += bytes([b, g, r])
            elif bpp == 32:
                row += _st.pack("<I", (r << 16) | (g << 8) | b)
            elif bpp == 16:
                if comp == 3:
                    v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
                else:
                    v = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3)
                row += _st.pack("<H", v)
        row += b"\x00" * (stride - len(row))
        rows.append(bytes(row))
    data = b"".join(rows)
    if dibsize == 40:
        dib = _st.pack("<IiiHHIIiiII", 40, W, -H if topdown else H, 1,
                       bpp, comp, len(data), 2835, 2835, 0, 0)
        data_off = 14 + dibsize + len(mask_bytes)
    else:
        dib = _st.pack("<IiiHHIIiiII", 124, W, H, 1, bpp, comp,
                       len(data), 2835, 2835, 0, 0)
        dib += _st.pack("<IIII", 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
        dib += b"\x00" * (124 - len(dib))
        data_off = 14 + 124
    fh = b"BM" + _st.pack("<IHHI", 14 + len(dib) + len(mask_bytes) + len(data), 0, 0, data_off)
    with open(path, "wb") as f:
        f.write(fh + dib + mask_bytes + data)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "work/image-test"
    os.makedirs(out, exist_ok=True)
    q = quadrants(320, 240)
    q.save(os.path.join(out, "quad.png"))
    q.save(os.path.join(out, "quad.bmp"))
    q.save(os.path.join(out, "quad.gif"))
    q.save(os.path.join(out, "quad.jpg"), quality=95)          # baseline
    q.save(os.path.join(out, "quad_prog.jpg"), quality=95, progressive=True)
    gradient(640, 480).save(os.path.join(out, "grad.jpg"), quality=92)
    gradient(640, 480).save(os.path.join(out, "grad.png"))
    quadrants(100, 80).save(os.path.join(out, "small.png"))    # fit-native
    quadrants(120, 480).save(os.path.join(out, "tall.png"))    # pillarbox fit
    q.convert("L").save(os.path.join(out, "gray.jpg"), quality=90)
    # Oversize dimensions (tiny compressed file): probe must reject.
    Image.new("RGB", (5000, 100), (10, 20, 30)).save(os.path.join(out, "huge.png"))
    # True Adam7-interlaced PNG (manual writer above).
    write_interlaced_png(os.path.join(out, "quad_interlaced.png"), q)
    # Palette PNG, RGBA PNG (alpha composite checks), 16-bit gray PNG.
    q.convert("P", palette=Image.ADAPTIVE, colors=4).save(os.path.join(out, "quad_pal.png"))
    rgba = Image.new("RGBA", (320, 240))
    rp = rgba.load()
    for yy in range(240):
        for xx in range(320):
            if yy < 120:
                rp[xx, yy] = (255, 0, 0, 255) if xx < 160 else (0, 255, 0, 128)
            else:
                rp[xx, yy] = (0, 0, 255, 255) if xx < 160 else (255, 255, 0, 0)
    rgba.save(os.path.join(out, "quad_rgba.png"))
    g16 = Image.new("I;16", (256, 256))
    gp = g16.load()
    for yy in range(256):
        for xx in range(256):
            gp[xx, yy] = (xx * 257)  # horizontal 0..65535 ramp
    g16.save(os.path.join(out, "gray16.png"))
    # BMP variants: 16-bit 555, 16-bit 565 bitfields, 32-bit V5 header,
    # top-down 24-bit (mask-offset / row-order regressions).
    write_bmp_variant(os.path.join(out, "quad16_555.bmp"), 16, 0)
    write_bmp_variant(os.path.join(out, "quad16_565bf.bmp"), 16, 3,
                      masks=(0xF800, 0x07E0, 0x001F))
    write_bmp_variant(os.path.join(out, "quad32v5.bmp"), 32, 3, dibsize=124)
    write_bmp_variant(os.path.join(out, "quad24td.bmp"), 24, 0, topdown=True)
    print(f"test images in {out}:")
    for name in sorted(os.listdir(out)):
        print(f"  {name} ({os.path.getsize(os.path.join(out, name))} B)")


if __name__ == "__main__":
    main()
