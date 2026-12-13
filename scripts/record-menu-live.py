#!/usr/bin/env python3
"""Record the live EZ-FLASH DE menu fixture as a 30 fps GIF.

Unlike record-menu-preview.py (which records a pre-posed scene fixture),
this drives the real kernel main loop in ezfomegade/tests/native-menu-live.c
through one continuous natural session with real button input:

  Start screen -> Settings (browse categories/submenus, back out with B)
  -> Start screen -> SD Card -> horizontal carousel (games via wrap,
  console folders, Videos folder with movie art) -> back to root.

Frames are grabbed live at 30 fps from the mGBA window; identical
consecutive frames are then run-length capped at 1500 ms so the GIF has
no multi-second static holds and no generated in-between frames.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
from PIL import Image, ImageGrab

# (xdotool key or None to just wait, seconds to hold after the press, label)
SEQUENCE = [
    (None, 1.6, "Start screen (Last Played selected)"),
    ("Down", 1.1, "Start: select SD Card"),
    ("Down", 1.1, "Start: select Settings"),
    ("x", 1.4, "Settings categories (A)"),
    ("Down", 0.8, "Settings: Games"),
    ("Down", 0.8, "Settings: Hardware"),
    ("Down", 0.9, "Settings: Open SYSTEM"),
    ("Up", 0.7, "Settings: Hardware"),
    ("Up", 0.7, "Settings: Games"),
    ("x", 1.4, "Games submenu (A)"),
    ("Down", 0.8, "Games: Auto save"),
    ("Down", 0.8, "Games: Quick start"),
    ("Down", 0.9, "Games: Addon settings"),
    ("z", 1.2, "Back to categories (B)"),
    ("Up", 0.8, "Settings: Interface"),
    ("x", 1.4, "Interface submenu (A)"),
    ("Down", 0.7, "Interface: Clock format"),
    ("Down", 0.7, "Interface: Language"),
    ("Down", 0.7, "Interface: Sounds"),
    ("Down", 0.9, "Interface: Theme"),
    ("z", 1.2, "Back to categories (B)"),
    ("z", 1.4, "Back to Start screen (B)"),
    ("Up", 1.1, "Start: select SD Card"),
    ("x", 1.6, "SD Card carousel (A)"),
    ("Left", 1.0, "Carousel: wrap to last game"),
    ("Left", 1.0, "Carousel: previous game"),
    ("Right", 0.9, "Carousel: next game"),
    ("Right", 0.9, "Carousel: wrap to first folder"),
    ("Right", 0.8, "Carousel: Game Gear folder"),
    ("Right", 0.8, "Carousel: Music folder"),
    ("Right", 0.8, "Carousel: NES folder"),
    ("Right", 0.8, "Carousel: PC Engine folder"),
    ("Right", 1.0, "Carousel: Videos folder"),
    ("x", 1.6, "Videos folder (A)"),
    ("Right", 1.2, "Videos: next movie"),
    ("Left", 1.0, "Videos: previous movie"),
    ("z", 1.4, "Back to SD root (B)"),
]
BOOT_WAIT = 6.0
PRESS_SECONDS = 0.09


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--fps", type=int, default=30)
    args = parser.parse_args()
    if os.environ.get("DSSMM_PRIVATE_GIF_DISPLAY") != "1":
        env = dict(os.environ, DSSMM_PRIVATE_GIF_DISPLAY="1")
        subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1024x768x24", sys.executable, __file__, *sys.argv[1:]], env=env, check=True)
        return
    assert 1 <= args.fps <= 30
    rom = args.rom.resolve()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    fps = args.fps

    # Build the input timeline in seconds from emulator start.
    events = []  # (time, kind, key, label)
    t = BOOT_WAIT
    for key, hold, label in SEQUENCE:
        if key:
            events.append((t, "keydown", key, label))
            events.append((t + PRESS_SECONDS, "keyup", key, label))
        t += PRESS_SECONDS + hold
    total_seconds = t + 0.3

    frames = []
    with tempfile.TemporaryDirectory(prefix="dssmm-live-gif-") as work:
        folder = Path(work)
        shutil.copy2(rom, folder / "preview.gba")
        env = dict(os.environ, SDL_AUDIODRIVER="dummy", XDG_CONFIG_HOME=str(folder / "config"))
        with (folder / "mgba.log").open("w") as log:
            emulator = subprocess.Popen([os.environ.get("MGBA_BIN", "/usr/games/mgba"),
                                         "-1", "preview.gba"], cwd=folder, env=env,
                                        stdout=log, stderr=subprocess.STDOUT)
            try:
                bounds = None
                deadline = time.monotonic() + 15
                while bounds is None:
                    assert emulator.poll() is None, "mGBA stopped before window appeared"
                    assert time.monotonic() < deadline, "mGBA window never appeared"
                    try:
                        windows = subprocess.check_output(["xdotool", "search", "--onlyvisible", "--pid", str(emulator.pid)], text=True).split()
                    except subprocess.CalledProcessError:
                        windows = []
                    for window in windows:
                        fields = dict(line.split("=", 1) for line in subprocess.check_output(
                            ["xdotool", "getwindowgeometry", "--shell", window], text=True).splitlines())
                        if (int(fields["WIDTH"]), int(fields["HEIGHT"])) == (240, 160):
                            subprocess.run(["xdotool", "windowmove", "--sync", window, "0", "0"], check=True)
                            bounds = (0, 0, 240, 160)
                            break
                    if bounds is None:
                        time.sleep(0.25)
                start = time.monotonic()
                total_frames = int(total_seconds * fps)
                event_index = 0
                for index in range(total_frames):
                    assert emulator.poll() is None, "mGBA stopped before capture completed"
                    now = (index + 1) / fps - PRESS_SECONDS
                    while event_index < len(events) and events[event_index][0] <= now:
                        _, kind, key, _label = events[event_index]
                        subprocess.run(["xdotool", kind, key], check=False)
                        event_index += 1
                    image = ImageGrab.grab(bbox=bounds, xdisplay=os.environ["DISPLAY"]).convert("RGB")
                    assert image.size == (240, 160)
                    frames.append(image)
                    delay = (index + 1) / fps - (time.monotonic() - start)
                    if delay > 0:
                        time.sleep(delay)
            finally:
                emulator.terminate()
                try:
                    emulator.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    emulator.kill()
                    emulator.wait()

    # Trim the boot splash: the kernel fades to white before the first menu.
    def white_fraction(image):
        px = image.resize((60, 40)).getdata()
        return sum(1 for r, g, b in px if r > 240 and g > 240 and b > 240) / len(px)

    trim = 0
    for i in range(5, len(frames)):
        if white_fraction(frames[i]) > 0.95:
            trim = i
            break
    frames = frames[trim:]
    # Realign input labels to trimmed frame indices.
    input_events = []
    for when, kind, key, label in events:
        if kind == "keydown":
            frame_index = int(when * fps) - trim
            if frame_index >= 0:
                input_events.append({"frame": frame_index, "key": key, "label": label})

    # Drop transitional half-drawn frames at the head of each input segment
    # (mode switches redraw the background, then panels, then content over
    # a few frames). A frame is a mid-redraw capture when its dark-content
    # mask is (nearly) a subset of the settled frame's mask while missing
    # substantial ink. Carousel motion frames place art outside the settled
    # mask, so they fail the subset test and are kept.
    def mask(image):
        gray = image.resize((120, 80)).convert("L").tobytes()
        return bytes(1 if v < 170 else 0 for v in gray)

    boundaries = [0] + [e["frame"] for e in input_events if 0 < e["frame"] < len(frames)] + [len(frames)]
    kept = []
    for seg_start, seg_end in zip(boundaries, boundaries[1:]):
        if seg_end - seg_start <= 1:
            kept.extend(frames[seg_start:seg_end])
            continue
        masks = [mask(frames[index]) for index in range(seg_start, seg_end)]
        ref_offset = max(range(len(masks)), key=lambda k: sum(masks[k]))
        settled = masks[ref_offset]
        settled_ink = sum(settled)
        for offset, m in enumerate(masks):
            if offset == len(masks) - 1:
                kept.append(frames[seg_start + offset])
                continue
            extra = sum(1 for a, b in zip(m, settled) if a and not b)
            missing = sum(1 for a, b in zip(m, settled) if b and not a)
            if settled_ink and extra < 0.04 * settled_ink and missing > 0.01 * settled_ink:
                continue
            kept.append(frames[seg_start + offset])
    frames = kept

    # Second pass, independent of segment boundaries: drop frames that are
    # dark-mask subsets of the frame ~200 ms later (blank-panel redraw
    # heads that straddle a segment boundary). Motion frames displace art,
    # giving them large extra ink against i+2, so they are kept.
    if len(frames) > 6:
        masks = [mask(image) for image in frames]
        drop = [False] * len(frames)
        for index in range(len(frames) - 6):
            ref = masks[index + 6]
            ref_ink = sum(ref)
            if not ref_ink:
                continue
            extra = sum(1 for a, b in zip(masks[index], ref) if a and not b)
            missing = sum(1 for a, b in zip(masks[index], ref) if b and not a)
            if extra < 0.04 * ref_ink and missing > 0.01 * ref_ink:
                drop[index] = True
        frames = [image for image, dropped in zip(frames, drop) if not dropped]

    # Run-length dedupe identical frames, capping any hold at 1500 ms.
    capped = []
    run_image = None
    run_length = 0

    def flush():
        if run_image is not None:
            capped.append((run_image, min(run_length, int(1.5 * fps))))

    for image in frames:
        key = image.tobytes()
        if run_image is not None and key == run_image.tobytes():
            run_length += 1
        else:
            flush()
            run_image = image
            run_length = 1
    flush()

    # Third pass on the run-length list: drop isolated low-ink frames
    # (blank-panel redraw flashes) whose ink collapses versus both
    # neighbours. Motion frames keep stable ink and survive.
    if len(capped) > 2:
        inks = [sum(1 for v in image.resize((120, 80)).convert("L").tobytes() if v < 170)
                for image, _count in capped]
        capped = [entry for i, entry in enumerate(capped)
                  if i == 0 or i == len(capped) - 1
                  or inks[i] >= 0.75 * min(inks[i - 1], inks[i + 1])]
    assert len(capped) > 20, "capture produced too few distinct frames"
    longest_ms = max(d for _, d in capped) * 1000 // fps

    samples = [image for image, _ in capped[::max(1, len(capped) // 64)]]
    sheet = Image.new("RGB", (240, 160 * len(samples)))
    for index, frame in enumerate(samples):
        sheet.paste(frame, (0, index * 160))
    palette = sheet.quantize(colors=256)
    encoded = []
    durations = []
    for image, count in capped:
        encoded.append(image.quantize(palette=palette, dither=Image.Dither.NONE)
                       .resize((480, 320), Image.Resampling.NEAREST))
        durations.append(round(count * 1000 / fps))
    # GIF frame durations are stored in centiseconds; quantize so the
    # sidecar totals match the encoded file.
    durations = [max(20, round(d / 10) * 10) for d in durations]
    longest_ms = max(durations)
    encoded[0].save(args.out, save_all=True, append_images=encoded[1:],
                    duration=durations, loop=0, optimize=True, disposal=2)
    record = {
        "sources": [{"name": rom.name, "sha256": hashlib.sha256(rom.read_bytes()).hexdigest()}],
        "size": [480, 320],
        "duration_ms": sum(durations),
        "frames": len(encoded),
        "unique_frames": len({im.tobytes() for im in encoded}),
        "longest_identical_run_ms": longest_ms,
        "sha256": hashlib.sha256(args.out.read_bytes()).hexdigest(),
        "presentation": "Live capture (stock SDL mGBA 0.10.1, nearest-neighbor 2x, no generated in-between frames) of the real EZ-FLASH OMEGA DE kernel main loop under mGBA using the native-menu-live fixture (virtual SD behind FatFs seams; all navigation through the kernel's own Start/Settings/SD functions with real button input): Start screen, Settings categories and Games/Interface submenus browsed then backed out with B, back at Start enter SD Card, horizontal carousel past games (wrap-around) and console folders into the Videos folder to show movie art, then back to root. US English. Identical-frame holds capped at 1500 ms.",
        "builders": "build-native-menu-live.py (native-live.gba from current source) + record-menu-live.py sequence (see inputs)",
        "inputs": input_events,
        "renderer": "stock SDL mGBA0.10.1, live kernel main-loop fixture; no BIOS supplied",
        "limits": "Synthetic artwork/storage. Showcase, not cartridge timing or hardware qualification.",
    }
    args.out.with_suffix(".json").write_text(json.dumps(record, indent=2) + "\n")
    print(args.out, "frames:", len(encoded), "duration_ms:", sum(durations), "trim:", trim)


if __name__ == "__main__":
    main()
