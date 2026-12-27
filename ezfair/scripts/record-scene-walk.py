#!/usr/bin/env python3
"""Record the deterministic ezfair scenario-20 scene walk as a README GIF.

The fixture ROM injects the key sequence itself (see scene_walk_keys in
tests/air-sd-mgba.c); this recorder only samples the native mGBA window.
Frames are stability-sampled so host presentation tears between redraws are
not captured, consecutive identical ticks are coalesced into one GIF frame,
and oversized static holds at the head/tail are capped. No frames are
interpolated or simulated.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
from PIL import Image, ImageGrab


def get_mgba_version(binary):
    output = subprocess.check_output(
        [binary, "--version"], text=True, stderr=subprocess.STDOUT)
    match = re.search(r"\b\d+\.\d+\.\d+\b", output)
    if not match:
        raise RuntimeError(f"could not parse mGBA version from: {output.strip()}")
    return match.group(0)


def find_window(pid):
    deadline = time.monotonic() + 20
    while time.monotonic() < deadline:
        try:
            windows = subprocess.check_output(
                ["xdotool", "search", "--onlyvisible", "--pid", str(pid)],
                text=True).split()
        except subprocess.CalledProcessError:
            windows = []
        for window in windows:
            fields = dict(line.split("=", 1) for line in subprocess.check_output(
                ["xdotool", "getwindowgeometry", "--shell", window],
                text=True).splitlines())
            if (int(fields["WIDTH"]), int(fields["HEIGHT"])) == (240, 160):
                subprocess.run(["xdotool", "windowmove", "--sync", window, "0", "0"],
                               check=True)
                subprocess.run(["xdotool", "windowactivate", "--sync", window],
                               check=False)
                return (0, 0, 240, 160)
        time.sleep(0.1)
    raise AssertionError("Native1x mGBA window not found")


def grab(display):
    return ImageGrab.grab(bbox=(0, 0, 240, 160), xdisplay=display).convert("RGB")


def grab_settled(display):
    # Require identical X11 grabs spanning at least 250 ms with rotating
    # poll intervals. A bare identical-run is not enough: browser redraws
    # present partial topbars/lists for several emulated frames while
    # FatFs scans run, and the slowed emulator can hold one partial
    # presentation across many quick polls. The span requirement outlasts
    # a redraw step; the rotation breaks phase locks with the frame rate.
    # If the scene never settles in the attempt budget, fall back to the
    # most frequent grab (tears are unique; settled variants repeat).
    from collections import Counter
    samples = []
    frame = grab(display)
    samples.append(frame)
    stable = 1
    stable_since = time.monotonic()
    for attempt in range(64):
        time.sleep((0.011, 0.023, 0.017, 0.041)[attempt % 4])
        candidate = grab(display)
        samples.append(candidate)
        if candidate.tobytes() == frame.tobytes():
            stable += 1
            if stable >= 6 and time.monotonic() - stable_since >= 0.25:
                return candidate
        else:
            frame = candidate
            stable = 1
            stable_since = time.monotonic()
    counts = Counter(sample.tobytes() for sample in samples)
    best_key = counts.most_common(1)[0][0]
    return next(sample for sample in samples if sample.tobytes() == best_key)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--fps", type=int, default=10)
    parser.add_argument("--frames", type=int, default=1700,
                        help="capture ticks to record (the walk ends with a static hold)")
    parser.add_argument("--min-unique-frames", type=int, default=80,
                        help="minimum unique settled frames a walk must produce")
    args = parser.parse_args()
    if os.environ.get("EZFAIR_SCENE_WALK_DISPLAY") != "1":
        env = dict(os.environ, EZFAIR_SCENE_WALK_DISPLAY="1")
        subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1024x768x24 -noreset",
                        sys.executable, __file__, *sys.argv[1:]], env=env, check=True)
        return
    assert args.frames > 0 and 5 <= args.fps <= 20
    rom = args.rom.resolve()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    emulator_binary = os.environ.get("MGBA_BIN", "/usr/games/mgba")
    emulator_version = get_mgba_version(emulator_binary)
    tick_ms = round(1000 / args.fps)
    with tempfile.TemporaryDirectory(prefix="ezfair-scene-walk-") as work:
        folder = Path(work)
        shutil.copy2(rom, folder / "preview.gba")
        env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="x11",
                   XDG_CONFIG_HOME=str(folder / "config"))
        with (folder / "mgba.log").open("w") as log:
            emulator = subprocess.Popen(
                [emulator_binary, "-1", "preview.gba"], cwd=folder, env=env,
                stdout=log, stderr=subprocess.STDOUT)
            frames, timings = [], []
            try:
                bounds = find_window(emulator.pid)
                assert bounds == (0, 0, 240, 160)
                for _ in range(3):
                    grab_settled(os.environ["DISPLAY"])
                    time.sleep(0.1)
                start = time.monotonic()
                for index in range(args.frames):
                    assert emulator.poll() is None, "mGBA stopped before capture completed"
                    frames.append(grab_settled(os.environ["DISPLAY"]))
                    timings.append(round(time.monotonic() - start, 4))
                    time.sleep(max(0, (index + 1) / args.fps - (time.monotonic() - start)))
            finally:
                emulator.terminate()
                try:
                    emulator.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    emulator.kill()
                    emulator.wait()
    groups = []
    for frame in frames:
        key = frame.tobytes()
        if groups and groups[-1][0] == key:
            groups[-1][1] += 1
        else:
            groups.append([key, 1, frame])
    assert len(groups) >= args.min_unique_frames, f"scene walk did not progress enough ({len(groups)} unique frames)"
    # Drop one/two-tick groups: presentation tears and mid-redraw partials
    # are brief, while every walked scene is held for several ticks.
    groups = [group for index, group in enumerate(groups)
              if group[1] >= 2 or index == 0 or index == len(groups) - 1]
    # Drop short transients sandwiched between identical settled frames.
    changed = True
    while changed:
        changed = False
        for index in range(1, len(groups) - 1):
            if groups[index - 1][0] == groups[index + 1][0] and groups[index][1] <= 3:
                groups[index - 1][1] += groups[index][1] + groups[index + 1][1]
                del groups[index:index + 2]
                changed = True
                break
    durations = [count * tick_ms for _, count, _ in groups]
    # Cap only the static boot/ending holds; every scene change is kept.
    if durations[0] > 1200:
        durations[0] = 1200
    if len(durations) > 1 and durations[1] > 1500:
        durations[1] = 1500
    if durations[-1] > 1500:
        durations[-1] = 1500
    # Natural pacing: linger on every settled scene for at least 500 ms
    # so key-step transitions read like real use instead of a rushed tour.
    durations = [min(max(duration, 500), 1500) for duration in durations]
    # Per-frame palettes: one shared 256-color palette cannot hold every
    # accent gradient row color plus the artwork, so cycling accents
    # shifted hue between frames. Each settled frame quantizes to its
    # own palette (no dithering), then upscales nearest-neighbour.
    encoded = [frame.quantize(colors=256, dither=Image.Dither.NONE)
               .resize((480, 320), Image.Resampling.NEAREST)
               for _, _, frame in groups]
    # Full frames only (no delta encoding): disposal=1 optimized GIFs store
    # partial updates that misrender when frames are extracted directly.
    encoded[0].save(args.out, save_all=True, append_images=encoded[1:],
                    duration=durations, loop=0, optimize=False, disposal=2)
    record = {
        "rom_sha256": hashlib.sha256(rom.read_bytes()).hexdigest(),
        "gif_sha256": hashlib.sha256(args.out.read_bytes()).hexdigest(),
        "ticks_captured": len(frames),
        "capture_seconds": timings[-1] if timings else 0,
        "unique_frames": len(groups),
        "duration_ms": sum(durations),
        "inputs": "deterministic in-fixture key sequence "
                  "(scene_walk_keys / scene_carousel_keys in "
                  "ezfair/tests/air-sd-mgba.c); no host key injection",
        "scenes": "in-fixture deterministic walk (scenario 20 menus tour "
                  "or scenario 26 carousel tour, per ROM fingerprint)",
        "renderer": f"stock SDL mGBA {emulator_version}, ezfair mGBA fixture ROM with the "
                    "reconstructed DSSMM image.bin; no BIOS supplied",
        "capture": "X11 native1x window framebuffer, stability-sampled settled "
                   "frames; identical consecutive ticks coalesced; head/tail "
                   "static holds capped",
        "conversion": "Pillow; per-frame adaptive palettes, nearest-neighbor2x, "
                      "full frames (no delta encoding), no interpolation "
                      "or simulated frames",
        "limits": "Synthetic games/artwork/storage in an emulator fixture. "
                  "Showcase only, not cartridge timing or hardware qualification.",
    }
    args.out.with_suffix(".json").write_text(json.dumps(record, indent=2) + "\n")
    print(args.out, f"{len(groups)} unique frames, {sum(durations)} ms")


if __name__ == "__main__":
    main()
