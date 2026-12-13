#!/usr/bin/env python3
"""Streaming showcase-GIF assembler (docs/media).

Joins real renderer captures without inventing frames: identical
consecutive frames are coalesced (holds capped), blank transition
frames can be dropped, and an optional fixed-tick retime samples the
coalesced timeline. A single shared 256-color palette is sampled
across every input clip (never one frame), frames are processed one
at a time and spilled to a temp directory, and the final GIF is saved
from lazily-opened temp frames so peak memory stays low regardless of
frame count. Segments are `path` or `path#start-end` (source frame
indices, end exclusive) for excerpts. Writes `<out>.json` sidecar
with source hashes and frame statistics.
"""
import argparse
import hashlib
import json
import shutil
import tempfile
from pathlib import Path

from PIL import Image


def is_blank(rgb):
    crop = rgb.crop((60, 60, 420, 260)).resize((90, 50))
    px = list(crop.getdata())
    vivid = sum(1 for r, g, b in px if max(r, g, b) - min(r, g, b) > 40 or (r + g + b) < 300)
    return vivid < len(px) * 0.008


def parse_segment(spec):
    if "#" in spec:
        path, _, rng = spec.rpartition("#")
        start, _, end = rng.partition("-")
        try:
            start_i, end_i = int(start), int(end)
            if start_i < 0 or end_i <= start_i:
                raise SystemExit(f"bad segment range in {spec!r} (need 0 <= start < end)")
            return Path(path), start_i, end_i
        except ValueError:
            raise SystemExit(f"bad segment range in {spec!r} (expected path#start-end)")
    return Path(spec), 0, None


def frame_range(im, start, end):
    if start < 0 or start >= im.n_frames:
        raise SystemExit(f"segment start {start} out of range (clip has {im.n_frames} frames)")
    stop = im.n_frames if end is None else min(end, im.n_frames)
    return range(start, stop)


def open_guarded(path):
    im = Image.open(path)
    if im.width * im.height > 64_000_000:
        raise SystemExit(f"frame too large to assemble safely: {path} ({im.width}x{im.height})")
    return im


def build_palette(segments):
    samples = []
    for path, start, end in segments:
        im = open_guarded(path)
        idx = list(frame_range(im, start, end))
        step = max(1, len(idx) // 4)
        for i in idx[::step][:4]:
            im.seek(i)
            samples.append(im.convert("RGB").resize((240, 160)))
        im.close()
    sheet = Image.new("RGB", (240, 160 * len(samples)))
    for k, s in enumerate(samples):
        sheet.paste(s, (0, k * 160))
    palette = sheet.quantize(colors=256)
    del samples, sheet
    return palette


def collect_frames(segments, palette, cap_ms, drop_blank, workdir):
    """Yield (temp_png, duration_ms) per coalesced frame, streaming."""
    kept_hashes = []
    durations = []
    last_hash = None
    n = 0
    for path, start, end in segments:
        im = open_guarded(path)
        for i in frame_range(im, start, end):
            im.seek(i)
            dur = im.info.get("duration", 50) or 50
            rgb = im.convert("RGB")
            if drop_blank and is_blank(rgb):
                if durations:
                    durations[-1] = min(durations[-1] + dur, cap_ms)
                del rgb
                continue
            pf = rgb.quantize(palette=palette, dither=Image.Dither.NONE)
            del rgb
            if pf.size != (480, 320):
                pf = pf.resize((480, 320), Image.Resampling.NEAREST)
            h = hashlib.sha256(pf.tobytes()).digest()
            if h == last_hash:
                durations[-1] = min(durations[-1] + dur, cap_ms)
                continue
            tmp = workdir / f"f{n:05d}.png"
            pf.save(tmp)
            kept_hashes.append(h)
            durations.append(min(dur, cap_ms))
            last_hash = h
            n += 1
            del pf
        im.close()
    return kept_hashes, durations


def retime_indices(durations, tick_ms):
    """Sample the coalesced timeline at fixed ticks; drop dup samples."""
    if tick_ms <= 0:
        return list(range(len(durations))), durations
    chosen = []
    t = 0
    idx = 0
    cum = durations[0] if durations else 0
    total = sum(durations)
    last = -1
    while t < total:
        while idx < len(durations) - 1 and t >= cum:
            idx += 1
            cum += durations[idx]
        if idx != last:
            chosen.append(idx)
            last = idx
        t += tick_ms
    return chosen, [tick_ms] * len(chosen)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", required=True, type=Path)
    p.add_argument("--cap-ms", type=int, default=700)
    p.add_argument("--retime-ms", type=int, default=0)
    p.add_argument("--speed", type=float, default=1.0,
                   help="duration scale applied after coalescing (e.g. 0.62)")
    p.add_argument("--drop-blank", action="store_true")
    p.add_argument("segments", nargs="+")
    a = p.parse_args()

    segments = [parse_segment(s) for s in a.segments]
    sources = [
        {"name": path.name, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
        for path, _, _ in segments
    ]
    workdir = Path(tempfile.mkdtemp(prefix=f"assemble-{a.out.stem}-"))

    try:
        return run(a, segments, sources, workdir)
    finally:
        shutil.rmtree(workdir, ignore_errors=True)


def run(a, segments, sources, workdir):
    palette = build_palette(segments)
    hashes, durations = collect_frames(segments, palette, a.cap_ms, a.drop_blank, workdir)
    unique = len(set(hashes))
    if a.speed != 1.0:
        durations = [max(40, int(round(d * a.speed / 10.0)) * 10) for d in durations]

    chosen, out_durations = retime_indices(durations, a.retime_ms)
    if not out_durations:
        raise SystemExit("no usable frames in segments (all blank or empty ranges)")
    longest = max(out_durations) if (out_durations and a.retime_ms <= 0) else a.retime_ms
    paths = [workdir / f"f{i:05d}.png" for i in chosen]
    images = [Image.open(p) for p in paths]
    images[0].save(
        a.out, save_all=True, append_images=images[1:], duration=out_durations,
        loop=0, disposal=1, optimize=True,
    )
    for im in images:
        im.close()

    record = {
        "sources": sources,
        "size": [480, 320],
        "duration_ms": sum(out_durations),
        "frames": len(out_durations),
        "unique_frames": unique,
        "longest_identical_run_ms": longest,
        "sha256": hashlib.sha256(a.out.read_bytes()).hexdigest(),
        "presentation": (
            "Native menu captures (stock SDL mGBA 0.10.1, nearest-neighbor 2x, "
            "no generated in-between frames); identical-frame holds capped "
            f"at {a.cap_ms} ms so no scene sits static"
        ),
    }
    a.out.with_suffix(".json").write_text(json.dumps(record, indent=2) + "\n")
    print(a.out, a.out.stat().st_size, "bytes,", record["frames"], "frames,",
          record["duration_ms"], "ms, unique", unique)


if __name__ == "__main__":
    main()
