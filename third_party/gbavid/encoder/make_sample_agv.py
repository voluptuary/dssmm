#!/usr/bin/env python3
"""Synthetic AGV sample encoder (format-compatible with the argie
EZ-FLASH .AGV player, gbavideo.github.io @325dbdbd).

Layout (from upstream player_sd.c):
  header 40B: magic AGV1, total_frames, vblanks_per_frame, audio_rate,
              audio_per_vblank, audio_offset, keyframe_interval,
              seek_15s_frames, seek_30s_frames, timer0_reload
  index: total_frames * u32 offsets (bit31 = keyframe), file-absolute
  video frames: 600B mode map (2400 4x4 cells, 2 bits each) + u16 payload
  audio: 8-bit signed PCM at audio_offset

Modes per 4x4 cell: 0 = copy previous (inter) / last color (key),
1 = solid (1 u16), 2 = two colors + mask (3 u16), 3 = four colors +
two masks (6 u16). Decoder: upstream-player/player_sd.c
decode_agv_frame().

Usage:
  make_sample_agv.py OUT.agv [--frames N] [--large]
--large writes a >32 MiB stream (static scene after an animated intro,
repeated inter/keyframe templates + repeated audio chunk) to exercise
SD streaming of very large files.
"""
import math
import struct
import sys

W, H = 240, 160
CW, CH = W // 4, H // 4          # 60x40 cells
RATE = 10512                     # Hz; timer0 reload 63940 -> 1596 clocks/sample
RELOAD = 63940
VPF = 3                          # 20 fps
FPS = 60 // VPF
KF = 20


def rgb555(r, g, b):
    return ((r >> 3) << 0) | ((g >> 3) << 5) | ((b >> 3) << 10)


def render_frame(f):
    """240x160 frame as list of RGB555 ints (row-major)."""
    px = [0] * (W * H)
    # background: horizontal bands, constant per 4x4 cell row
    for cy in range(CH):
        base = rgb555(20 + cy * 3, 40, 90 - cy)
        for y in range(cy * 4, cy * 4 + 4):
            row = y * W
            for x in range(W):
                px[row + x] = base
    # moving box (16x16 white with red border), bounces horizontally
    span = W - 32
    bx = 8 + (f * 3) % span
    by = 60 + (f // 30) % 40
    white = rgb555(255, 255, 255)
    red = rgb555(255, 64, 64)
    for y in range(by, by + 16):
        for x in range(bx, bx + 16):
            if 0 <= x < W and 0 <= y < H:
                border = x < bx + 2 or x >= bx + 14 or y < by + 2 or y >= by + 14
                px[y * W + x] = red if border else white
    # bottom bar (cell-constant rows 36..39 green)
    green = rgb555(32, 200, 96)
    for y in range(144, 160):
        row = y * W
        for x in range(W):
            px[row + x] = green
    return px


def cells_of(px):
    cells = []
    for cy in range(CH):
        for cx in range(CW):
            vals = []
            for y in range(cy * 4, cy * 4 + 4):
                row = y * W + cx * 4
                vals.extend(px[row:row + 4])
            cells.append(vals)
    return cells


def nearest(c, palette):
    cr, cg, cb = c & 31, (c >> 5) & 31, (c >> 10) & 31
    best, bd = palette[0], 1 << 30
    for p in palette:
        d = ((cr - (p & 31)) ** 2 + (cg - ((p >> 5) & 31)) ** 2 +
             (cb - ((p >> 10) & 31)) ** 2)
        if d < bd:
            bd, best = d, p
    return best


def encode_frame(cells, prev_cells, is_key):
    """Returns frame bytes. prev_cells None for keyframes."""
    modes = bytearray(600)
    payload = bytearray()
    for idx, vals in enumerate(cells):
        mode = None
        if prev_cells is not None and vals == prev_cells[idx]:
            mode = 0
        else:
            distinct = []
            for v in vals:
                if v not in distinct:
                    distinct.append(v)
            if len(distinct) == 1:
                mode = 1
                payload += struct.pack('<H', distinct[0])
            elif len(distinct) == 2:
                mode = 2
                c0, c1 = distinct
                mask = 0
                # 8 pixel-pairs row-major; field bit0 selects px0==c1, bit1 px1==c1
                for pair in range(8):
                    p0 = vals[pair * 2]
                    p1 = vals[pair * 2 + 1]
                    f = (1 if p0 == c1 else 0) | (2 if p1 == c1 else 0)
                    mask |= f << (2 * pair)
                payload += struct.pack('<HHH', c0, c1, mask)
            else:
                mode = 3
                # top-4 colors by frequency, exact if <=4 distinct
                freq = {}
                for v in vals:
                    freq[v] = freq.get(v, 0) + 1
                top = sorted(freq, key=lambda c: -freq[c])[:4]
                while len(top) < 4:
                    top.append(top[0])
                mapped = [v if v in top else nearest(v, top) for v in vals]
                # Per-pixel 2-bit color indices: m0 = pixels 0..7, m1 = pixels 8..15
                idxs = [top.index(v) for v in mapped]
                m0 = 0
                m1 = 0
                for k in range(8):
                    m0 |= idxs[k] << (2 * k)
                    m1 |= idxs[8 + k] << (2 * k)
                payload += struct.pack('<HHHHHH', top[0], top[1], top[2], top[3], m0, m1)
        modes[idx >> 2] |= mode << ((idx & 3) << 1)
    return bytes(modes) + bytes(payload)


def sine_chunk(seconds=1):
    out = bytearray()
    n = RATE * seconds
    for i in range(n):
        t = i / RATE
        f = 220.0 * (2.0 ** (t * 0.5))
        v = int(90 * math.sin(2 * math.pi * f * t))
        out.append(max(-128, min(127, v)) & 0xFF)
    return bytes(out)


def build(out_path, total_frames, large=False):
    frames = []
    prev_cells = None
    prev_static_key = None
    prev_static_inter = None
    freeze_at = 400
    for f in range(total_frames):
        is_key = (f % KF == 0)
        if large and f >= freeze_at:
            # static scene: reuse templates (box frozen at freeze_at-1 pose)
            if is_key:
                frames.append(prev_static_key)
            else:
                frames.append(prev_static_inter)
            continue
        px = render_frame(f)
        cells = cells_of(px)
        data = encode_frame(cells, None if is_key else prev_cells, is_key)
        frames.append(data)
        prev_cells = cells
        if large and f == freeze_at - 1:
            # static templates: key = this frame re-encoded as keyframe;
            # inter against itself = all mode0
            prev_static_key = encode_frame(cells, None, True)
            prev_static_inter = bytes(600)

    header_len = 40
    index_len = total_frames * 4
    first_off = (header_len + index_len + 15) & ~15
    offsets = []
    pos = first_off
    for f, data in enumerate(frames):
        off = pos | (0x80000000 if f % KF == 0 else 0)
        offsets.append(off)
        pos += len(data)
    audio_offset = pos
    total_audio = (total_frames * RATE) // FPS
    chunk = sine_chunk(1)
    audio = (chunk * (total_audio // len(chunk) + 1))[:total_audio]

    hdr = struct.pack('<10I', 0x31564741, total_frames, VPF, RATE,
                      RATE // 60, audio_offset, KF, FPS * 15, FPS * 30, RELOAD)
    with open(out_path, 'wb') as fh:
        fh.write(hdr)
        fh.write(struct.pack('<%dI' % total_frames, *offsets))
        fh.write(b'\x00' * (first_off - header_len - index_len))
        for data in frames:
            fh.write(data)
        fh.write(audio)
    print(f'{out_path}: frames={total_frames} audio_off={audio_offset} '
          f'audio={len(audio)} total={audio_offset + len(audio)}')


if __name__ == '__main__':
    out = sys.argv[1]
    large = '--large' in sys.argv
    frames = 60000 if large else 240
    for a in sys.argv[2:]:
        if a.startswith('--frames='):
            frames = int(a.split('=', 1)[1])
    build(out, frames, large)
