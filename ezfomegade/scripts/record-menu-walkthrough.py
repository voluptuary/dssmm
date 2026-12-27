#!/usr/bin/env python3
"""Record the ezfomegade walkthrough GIF (Start -> Settings -> SD carousel
-> Videos -> back out -> Start) as one continuous natural user flow.
With --carousels, record the carousel-tour GIF instead (one boot-mode
session per view: H/T/V/F/M/L/S, spliced in order).

Method (fresh; not the earlier live-capture recorder): three mGBA sessions
of the native-menu-walkthrough fixture ROMs (build-native-menu-walkthrough.py
--mode G/M/R), each driven by real xdotool key pulses while the recorder
tight-grabs the native 1x window and keeps only distinct presented frames
with timestamps.  The fixture drives the production Start/Settings windows
and the production horizontal-carousel motion path, so carousel moves show
the renderer's own animation steps.  Sessions are spliced at the Videos
folder entry/exit (the PSRAM record window is read-only in mGBA, so one ROM
image can pre-write only one record set: games, or movies).
Assembly: identical-frame holds are the measured distinct-frame durations
(capped at 1000 ms), single redraw-head frames (ink a strict subset of the
next settled frame) are dropped within each session, and frames are encoded
full-frame at 2x nearest-neighbor with per-frame adaptive 256-color
palettes.  (A single shared palette sampled across all sessions starves the
Videos movie posters of hue -- poster reds/blacks quantize to the nearest
settings-blue/grey entries and shift green; per-frame palettes keep every
frame's own colours, as in ezfair/scripts/record-scene-walk.py.)  No frames
are interpolated or simulated.

Scene progression (the exact key scripts are G_SEQUENCE / M_SEQUENCE /
R_SEQUENCE below; the full written method for future agents is the
ezflash-menus walkthrough section of docs/media/README.md):
  G (full flow): Start -> Settings (Games toggle; Interface clock/
  language; View options Box/Bottom, Animations On, Small; Pale Blue
  accent throughout -- do not cycle Color) -> back out -> SD carousel
  -> Videos (trim at the A press).
  M (boot into Videos): 300 -> Right x4 -> Left; end on the hold.
  R (boot at SD root on Videos): hold -> B -> Start (loop close).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image, ImageGrab

root = Path(__file__).resolve().parents[1]
repo = root.parent

# (key, hold_after_seconds, label); key None = initial hold only.
G_SEQUENCE = [
    (None, 1.5, "Start screen (Tiny Digger last played)"),
    ("Down", 0.55, "Start: select SD Card"),
    ("Down", 0.7, "Start: select Settings"),
    ("x", 1.0, "Settings categories (A)"),
    ("Down", 0.45, "Settings: Games"),
    ("Down", 0.45, "Settings: Hardware"),
    ("Down", 0.45, "Settings: Open SYSTEM"),
    ("Down", 0.6, "Settings: Help"),
    ("Up", 0.4, "Settings: Open SYSTEM"),
    ("Up", 0.4, "Settings: Hardware"),
    ("Up", 0.5, "Settings: Games"),
    ("x", 0.9, "Games settings (A)"),
    ("Down", 0.45, "Games: Auto save"),
    ("Right", 0.6, "Auto save: Off -> On"),
    ("Down", 0.45, "Games: Quick start"),
    ("Down", 0.55, "Games: Addon settings"),
    ("z", 0.85, "Back to Settings categories (B)"),
    ("Up", 0.5, "Settings: Interface"),
    ("x", 0.9, "Interface settings (A)"),
    ("Down", 0.5, "Interface: Clock format"),
    ("Right", 0.65, "Clock format: 24 hour -> 12 hour"),
    ("Down", 0.55, "Interface: Language (English (US))"),
    ("Down", 0.4, "Interface: Sounds"),
    ("Down", 0.4, "Interface: Theme"),
    ("Down", 0.65, "Interface: Color (Pale Blue throughout)"),
    ("Down", 0.45, "Interface: Load style"),
    ("Down", 0.45, "Interface: View mode"),
    ("Down", 0.55, "Interface: View options"),
    ("Down", 0.4, "Interface: Wrap list"),
    ("Down", 0.4, "Interface: Start screen"),
    ("Down", 0.4, "Interface: Boot to"),
    ("Down", 0.65, "Interface: Featured"),
    ("Up", 0.35, "Interface: Boot to"),
    ("Up", 0.35, "Interface: Start screen"),
    ("Up", 0.35, "Interface: Wrap list"),
    ("Up", 0.55, "Interface: View options"),
    ("x", 1.05, "View options (A)"),
    ("Down", 0.4, "View options: Clean list"),
    ("Down", 0.4, "View options: List folders"),
    ("Down", 0.5, "View options: Thumbnails"),
    ("Right", 0.7, "Thumbnails: Title -> Box"),
    ("Down", 0.5, "View options: Art position"),
    ("Right", 0.7, "Art position: Center -> Bottom"),
    ("Down", 0.45, "View options: Art border"),
    ("Down", 0.45, "View options: Rounded corners"),
    ("Down", 0.55, "View options: Animations (On)"),
    ("Down", 0.7, "View options: Side size (Small)"),
    ("z", 0.9, "Back to Interface (B)"),
    ("z", 0.7, "Back to Settings categories (B)"),
    ("z", 1.1, "Back to Start screen (B)"),
    ("Up", 0.6, "Start: select SD Card"),
    ("x", 1.25, "SD Card carousel (A)"),
    ("Right", 0.8, "Carousel: NES folder"),
    ("Right", 0.8, "Carousel: PC Engine folder"),
    ("Right", 0.8, "Carousel: Game Gear folder"),
    ("Right", 0.9, "Carousel: Videos folder"),
    ("x", 0.3, "Videos folder (A)"),
]
# The G session ends at the A press on Videos (its own movie records are
# the games pack, so frames after the transition are discarded); the movie
# frames come from the M session (its record pack holds the movie entries).
G_TRIM_AFTER_ENTER = -0.001

M_SEQUENCE = [
    (None, 1.2, "Videos folder: first movie"),
    ("Right", 0.9, "Videos: next movie"),
    ("Right", 0.9, "Videos: next movie"),
    ("Right", 0.9, "Videos: next movie"),
    ("Right", 0.9, "Videos: Fight Club"),
    ("Left", 1.0, "Videos: previous movie"),
]

R_SEQUENCE = [
    (None, 1.2, "SD Card root (Videos folder)"),
    ("z", 1.6, "Back to Start screen (B)"),
]

# --carousels tour sessions (same capture framework; one view per session,
# hard-cut splices between sessions).  Games scroll in H/T/V/L/S, folders
# in F, movies in M (the menus M session, .agv entries).
CAROUSEL_SEQUENCES = {
    "h": [
        (None, 1.2, "Horizontal Box: Tiny Digger"),
        ("Right", 0.85, "Horizontal Box: Dino Splash"),
        ("Right", 0.85, "Horizontal Box: Solar Knight"),
        ("Right", 0.85, "Horizontal Box: Cyber Fox"),
        ("Right", 0.85, "Horizontal Box: Space Marauder"),
        ("Left", 0.85, "Horizontal Box: Cyber Fox"),
        ("Right", 0.85, "Horizontal Box: Space Marauder"),
    ],
    "t": [
        (None, 1.2, "Horizontal Title: Tiny Digger"),
        ("Right", 0.85, "Horizontal Title: Dino Splash"),
        ("Right", 0.85, "Horizontal Title: Solar Knight"),
        ("Right", 0.85, "Horizontal Title: Cyber Fox"),
        ("Right", 0.85, "Horizontal Title: Space Marauder"),
        ("Left", 0.85, "Horizontal Title: Cyber Fox"),
        ("Right", 0.85, "Horizontal Title: Space Marauder"),
    ],
    "v": [
        (None, 1.2, "Vertical Box: Tiny Digger"),
        ("Down", 0.85, "Vertical Box: Dino Splash"),
        ("Down", 0.85, "Vertical Box: Solar Knight"),
        ("Down", 0.85, "Vertical Box: Cyber Fox"),
        ("Up", 0.85, "Vertical Box: Solar Knight"),
    ],
    "f": [
        (None, 1.2, "Folders: Game Boy"),
        ("Right", 0.85, "Folders: NES"),
        ("Right", 0.85, "Folders: PC Engine"),
        ("Right", 0.85, "Folders: Game Gear"),
        ("Right", 0.85, "Folders: Videos"),
        ("Right", 0.85, "Folders: Music"),
        ("Left", 0.85, "Folders: Videos"),
    ],
    "m": M_SEQUENCE,
    "l": [
        (None, 1.1, "List art: Tiny Digger"),
        ("Down", 0.7, "List art: Dino Splash"),
        ("Down", 0.7, "List art: Solar Knight"),
        ("Down", 0.7, "List art: Cyber Fox"),
        ("Down", 0.7, "List art: Space Marauder"),
        ("Up", 0.7, "List art: Cyber Fox"),
    ],
    "s": [
        (None, 1.1, "List: Tiny Digger"),
        ("Down", 0.7, "List: Dino Splash"),
        ("Down", 0.7, "List: Solar Knight"),
        ("Down", 0.7, "List: Cyber Fox"),
        ("Down", 0.7, "List: Space Marauder"),
        ("Up", 0.7, "List: Cyber Fox"),
    ],
}
CAROUSEL_ORDER = ["h", "t", "v", "f", "m", "l", "s"]
CAROUSEL_SPECS = {
    "h": ("games", "H"),
    "t": ("games", "T"),
    "v": ("games", "V"),
    "f": ("games", "F"),
    "m": ("movies", "M"),
    "l": ("games", "L"),
    "s": ("games", "S"),
}

KEY_HOLD = 0.07


def build_roms(force, specs=None):
    roms = {}
    if specs is None:
        specs = {
            "g": ("games", "G"),
            "m": ("movies", "M"),
            "r": ("games", "R"),
        }
    for tag, (records, mode) in specs.items():
        out = root / "build" / f"native-walkthrough-{tag}.gba"
        roms[tag] = out
        if force or not out.exists():
            subprocess.run([sys.executable, str(root / "scripts/build-native-menu-walkthrough.py"),
                            "--records", records, "--mode", mode], check=True)
            shutil.copy2(root / "build/native-walkthrough.gba", out)
    return roms


def record_session(rom, sequence, frames_dir, tag):
    """Drive one fixture ROM; return (distinct_frames, events).

    distinct_frames: list of (t_seconds, png_path) for frames whose bytes
    differ from the previous kept frame.  events: (t, key, label).
    """
    events = []
    t = 0.0
    for key, hold, label in sequence:
        if key:
            events.append((t, "keydown", key, label))
            events.append((t + KEY_HOLD, "keyup", key, label))
        t += (KEY_HOLD if key else 0.0) + hold
    total = t + 0.2

    frames_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dssmm-walk-") as work:
        folder = Path(work)
        shutil.copy2(rom, folder / "preview.gba")
        env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="x11", XDG_CONFIG_HOME=str(folder / "config"))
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
                        windows = subprocess.check_output(
                            ["xdotool", "search", "--onlyvisible", "--pid", str(emulator.pid)],
                            text=True).split()
                    except subprocess.CalledProcessError:
                        windows = []
                    for window in windows:
                        fields = dict(line.split("=", 1) for line in subprocess.check_output(
                            ["xdotool", "getwindowgeometry", "--shell", window], text=True).splitlines())
                        if (int(fields["WIDTH"]), int(fields["HEIGHT"])) == (240, 160):
                            subprocess.run(["xdotool", "windowmove", "--sync", window, "0", "0"], check=True)
                            subprocess.run(["xdotool", "windowactivate", "--sync", window], check=False)
                            bounds = (0, 0, 240, 160)
                            break
                    if bounds is None:
                        time.sleep(0.2)
                display = os.environ["DISPLAY"]
                # Boot/settling preroll (discarded): splash fade + first draw.
                time.sleep(1.8)
                start = time.monotonic()
                index = 0
                event_index = 0
                kept = []
                last_hash = None
                inputs = []
                while True:
                    now = time.monotonic() - start
                    if now >= total:
                        break
                    assert emulator.poll() is None, "mGBA stopped during capture"
                    while event_index < len(events) and events[event_index][0] <= now:
                        etime, kind, key, label = events[event_index]
                        subprocess.run(["xdotool", kind, key], stdout=subprocess.DEVNULL,
                                       stderr=subprocess.DEVNULL)
                        if kind == "keydown":
                            inputs.append({"t": round(etime, 3), "key": key, "label": label})
                        event_index += 1
                    image = ImageGrab.grab(bbox=bounds, xdisplay=display).convert("RGB")
                    assert image.size == (240, 160)
                    digest = hashlib.sha256(image.tobytes()).digest()
                    if digest != last_hash:
                        path = frames_dir / f"{tag}-{index:04d}.png"
                        image.save(path)
                        kept.append((round(now, 3), path))
                        index += 1
                        last_hash = digest
                    time.sleep(0.004)
                return kept, inputs, total
            finally:
                emulator.terminate()
                try:
                    emulator.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    emulator.kill()
                    emulator.wait()


def ink_mask(image):
    gray = image.convert("L").tobytes()
    return bytes(1 if v < 170 else 0 for v in gray)


def _drop_one_pass(frames):
    images = [Image.open(path).convert("RGB") for _, path in frames]
    masks = [ink_mask(im.resize((120, 80))) for im in images]
    inks = [sum(m) for m in masks]
    durations = []
    for i, (t, _) in enumerate(frames):
        nxt = frames[i + 1][0] if i + 1 < len(frames) else t + 0.55
        durations.append(nxt - t)
    kept = []
    carried = 0.0
    dropped_any = False
    for i, frame in enumerate(frames):
        drop = False
        if 0 < i < len(frames) - 1 and durations[i] < 0.30 and inks[i + 1] > 0:
            extra = sum(1 for a, b in zip(masks[i], masks[i + 1]) if a and not b)
            missing = sum(1 for a, b in zip(masks[i], masks[i + 1]) if b and not a)
            reference = inks[i + 1]
            subset = extra < 0.03 * reference and missing > 0.03 * reference
            collapse = inks[i] < 0.80 * min(inks[i - 1], inks[i + 1])
            drop = subset or collapse
        if drop:
            carried += durations[i]
            dropped_any = True
            continue
        kept.append((frame[0], frame[1], durations[i] + carried))
        carried = 0.0
    return kept, dropped_any


def drop_redraw_heads(frames):
    """Drop distinct frames that are redraw heads: their ink is a subset of
    the next distinct frame while missing substantial ink (blank panel /
    caption redraws presented between animation steps), or their ink
    collapses versus both neighbours.  Motion steps move art outside the
    next frame's ink and keep stable ink, so they are kept.  Caption
    redraws can span several presented frames (each partial frame is a
    subset only of the next partial), so iterate until stable."""
    current = [(t, p) for (t, p) in frames]
    result = None
    for _ in range(4):
        if len(current) < 3:
            break
        result, dropped_any = _drop_one_pass(current)
        current = [(t, p) for (t, p, _d) in result]
        if not dropped_any:
            break
    if result is None:
        return [(t, p, 0.55) for (t, p) in current]
    # Final durations from the surviving frames' timestamps.
    final = []
    for i, (t, p) in enumerate(current):
        nxt = current[i + 1][0] if i + 1 < len(current) else t + 0.55
        final.append((t, p, nxt - t))
    return final


def get_mgba_version(binary):
    output = subprocess.check_output(
        [binary, "--version"], text=True, stderr=subprocess.STDOUT)
    match = re.search(r"\b\d+\.\d+\.\d+\b", output)
    if not match:
        raise RuntimeError(f"could not parse mGBA version from: {output.strip()}")
    return match.group(0)


def carousels_presentation(version):
    return (
        f"Carousel tour capture (stock SDL mGBA {version}, nearest-neighbor 2x, "
        "no generated in-between frames) of the production EZ-FLASH DE SD "
        "browser in the native-menu-walkthrough fixture, one session per view "
        "spliced in order: horizontal Box carousel over the demo games "
        "(small side art, bottom aligned), horizontal Title carousel "
        "(equal sides), vertical Box carousel, horizontal custom-folder "
        "carousel (folder-art.zip console folders; Videos = custom V thumb; "
        "Music = M letter thumb), Videos movie-art carousel (.agv entries, "
        "all IMGS2 movie art), list-art view and list view. Pale Blue accent "
        "throughout; carousel motion is the production "
        "Launcher_AnimateCarouselMove path (horizontal/vertical); holds are "
        "measured distinct-frame durations capped at 1000 ms with single "
        "redraw-head frames dropped; per-frame adaptive palettes preserve "
        "artwork colours. Sessions are fixture boot modes H/T/V/F/M/L/S "
        "(build-native-menu-walkthrough.py --mode); the PSRAM record window "
        "is read-only under mGBA, so each ROM pre-writes one record set."
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=None)
    parser.add_argument("--build", action="store_true", help="rebuild the fixture ROMs")
    parser.add_argument("--carousels", action="store_true",
                        help="record the carousel-tour GIF (ezflash-carousels) instead of the menus walk")
    args = parser.parse_args()
    if args.out is None:
        args.out = repo / ("docs/media/ezflash-carousels.gif" if args.carousels
                           else "docs/media/ezflash-menus.gif")
    if os.environ.get("DSSMM_WALK_DISPLAY") != "1":
        env = dict(os.environ, DSSMM_WALK_DISPLAY="1")
        subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1024x768x24 -noreset",
                        sys.executable, __file__, *sys.argv[1:]], env=env, check=True)
        return
    emulator_version = get_mgba_version(
        os.environ.get("MGBA_BIN", "/usr/games/mgba"))

    if args.carousels:
        roms = build_roms(args.build, CAROUSEL_SPECS)
        sessions = [(tag, roms[tag], CAROUSEL_SEQUENCES[tag]) for tag in CAROUSEL_ORDER]
    else:
        roms = build_roms(args.build)
        sessions = [
            ("g", roms["g"], G_SEQUENCE),
            ("m", roms["m"], M_SEQUENCE),
            ("r", roms["r"], R_SEQUENCE),
        ]
    with tempfile.TemporaryDirectory(prefix="dssmm-walk-frames-") as tmp:
        frames_root = Path(tmp)
        all_frames = []   # (png_path, duration_s)
        frame_marks = []  # (session_tag, t) parallel to all_frames for input mapping
        session_inputs = {}
        for tag, rom, sequence in sessions:
            kept, inputs, total = record_session(rom, sequence, frames_root / tag, tag)
            session_inputs[tag] = inputs
            if tag == "g":
                enter_t = [e["t"] for e in inputs if e["label"] == "Videos folder (A)"][0]
                trim = enter_t + G_TRIM_AFTER_ENTER
                kept = [(t, p) for (t, p) in kept if t <= trim]
                total = trim
            dropped = drop_redraw_heads(kept)
            print(tag, "distinct", len(kept), "-> kept", len(dropped), flush=True)
            for t, path, dur in dropped:
                all_frames.append((path, dur))
                frame_marks.append((tag, t))
            # Last frame of a session: extend to a natural hold (the splice
            # cut or loop point), capped below.
            if all_frames:
                path, dur = all_frames[-1]
                all_frames[-1] = (path, max(dur, 0.55))

        assert len(all_frames) > 100, f"walk produced too few frames ({len(all_frames)})"

        # Per-frame adaptive palettes: a shared palette sampled across the
        # whole walk is dominated by the settings screens and shifts the
        # movie-poster colours (measured on the shared-palette take).
        encoded = []
        durations_ms = []
        for path, dur_s in all_frames:
            image = Image.open(path).convert("RGB")
            encoded.append(image.quantize(colors=256, dither=Image.Dither.NONE)
                           .resize((480, 320), Image.Resampling.NEAREST))
            ms = int(round(dur_s * 1000 / 10.0)) * 10
            durations_ms.append(max(20, min(1000, ms)))
        args.out.parent.mkdir(parents=True, exist_ok=True)
        encoded[0].save(args.out, save_all=True, append_images=encoded[1:],
                        duration=durations_ms, loop=0, optimize=False, disposal=2)

        # Map recorded inputs to global frame indices.
        marks_by_tag = {}
        for idx, (tag, t) in enumerate(frame_marks):
            marks_by_tag.setdefault(tag, []).append((t, idx))
        inputs_out = []
        for tag, _, _ in sessions:
            for event in session_inputs[tag]:
                idx = None
                for t, frame_idx in marks_by_tag.get(tag, []):
                    if t >= event["t"]:
                        idx = frame_idx
                        break
                if idx is not None:
                    inputs_out.append({"session": tag, "frame": idx,
                                       "key": event["key"], "label": event["label"]})

        record = {
            "sources": [
                {"name": roms[tag].name, "sha256": hashlib.sha256(roms[tag].read_bytes()).hexdigest()}
                for tag, _, _ in sessions
            ],
            "builders": "ezfomegade/scripts/build-native-menu-walkthrough.py (--records games|movies --mode G|M|R|H|T|V|F|L|S) + ezfomegade/scripts/record-menu-walkthrough.py" + (" --carousels" if args.carousels else ""),
            "size": [480, 320],
            "duration_ms": sum(durations_ms),
            "frames": len(encoded),
            "unique_frames": len({im.tobytes() for im in encoded}),
            "longest_identical_run_ms": max(durations_ms),
            "sha256": hashlib.sha256(args.out.read_bytes()).hexdigest(),
            "presentation": (carousels_presentation(emulator_version) if args.carousels else (
                f"Continuous walkthrough capture (stock SDL mGBA {emulator_version}, nearest-neighbor 2x, "
                "no generated in-between frames) of the production EZ-FLASH DE windows in the "
                "native-menu-walkthrough fixture: Start screen (Tiny Digger last played, Title "
                "art at native aspect) -> Settings categories -> Games submenu (Auto save "
                "toggled) -> Interface (Clock format 24h->12h, Language English (US), Color "
                "Pale Blue throughout) -> View options (Thumbnails Title->Box, Art position "
                "Center->Bottom; Animations On, Side size Small) -> back out to Start -> SD "
                "Card horizontal carousel (custom folder-art console folders, Videos = custom "
                "V thumb) -> Videos folder movie-art carousel (.agv entries) -> back out to "
                "the SD root -> back out to the Start screen (per-frame adaptive palettes "
                "preserve poster colours). Three mGBA sessions spliced at the Videos "
                "entry/exit (G/M/R fixture builds; see builders): the PSRAM record window is "
                "read-only under mGBA, so each ROM image pre-writes one record set. Carousel "
                "motion is the production Launcher_AnimateCarouselMove path; "
                "identical-frame holds are measured and capped at 1000 ms; single "
                "redraw-head frames are dropped."
            )),
            "inputs": inputs_out,
            "renderer": f"stock SDL mGBA {emulator_version}, native-menu-walkthrough fixture (production Start/Settings windows and carousel motion; seeded records/artwork seams); no BIOS supplied",
            "limits": "Synthetic artwork/storage. Showcase, not cartridge timing or hardware qualification.",
        }
        args.out.with_suffix(".json").write_text(json.dumps(record, indent=2) + "\n")
        print(args.out, args.out.stat().st_size, "bytes,", len(encoded), "frames,",
              sum(durations_ms), "ms")


if __name__ == "__main__":
    main()
