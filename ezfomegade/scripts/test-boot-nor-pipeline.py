#!/usr/bin/env python3
"""Real-pipeline NOR panel verification for EZ-FLASH OMEGA DE.

Boots the production kernel payload (cart-boundary wraps only, see
tests/boot-bridge.c) in mGBA over a real FAT32 SD image holding a test
ROM plus matched 120x80 artwork, walks the kernel's own menus with
scripted key presses (scan-count events in the bridge), and captures
the screens an end user sees. NOR flash primitives are mocked behind
the DSSMM_NOR_MOCK seam; the first erase/program call can hold the
wait panel on screen until the runner presses an emulator key, which
is the deterministic point for the Writing/Deleting/Formatting
captures. All other SD traffic is real FatFs over the card image. The mock
also supplies catalog entries/counts because stock mGBA cannot represent
the cartridge's NOR-mapped ROM window; production menus and panels still run.

Scenarios (key scripts in tests/boot-bridge.c):
  write       start -> SD list -> ATEST.GBA menu -> Write to NOR clean
  last-played-write open ATEST.GBA from Start while AAA.GBA owns SD index zero
  delete      start -> NOR list -> management menu -> Delete
  menu-walk   move the management-menu highlight twice and inspect old rows
  boot-menu-walk open a GBA game menu and inspect rows after two moves
  format      start -> NOR list -> management menu -> Format all
              (stops on the "Are you sure?" confirmation)
  format-go   format, then confirm (Formatting panel, chip-erase hold)

The verifier runs the SD and Last Played write scenarios end-to-end. Use
`bash scripts/test-boot-nor-pipeline.sh delete` for the slower delete-panel
replay; production erase/progress assertions remain in
`test-nor-delete-title-host.sh`, and the shared panel renderer is covered by the
write replay and `test-nor-write-art-host.sh`.

Captures and a JSON summary land in build-boot-harness/nor-pipeline/
<scenario>/. Software evidence only; no hardware claim.
"""
import argparse
import hashlib
import json
import os
import struct
import subprocess
import sys
import time
from pathlib import Path
from shutil import copyfile

ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = ROOT.parent
sys.path.insert(0, str(REPO_ROOT / "scripts"))

from boot_harness_common import assemble_boot_rom, make_sd_image

BUILD = ROOT / "build-boot-harness"
OUT_ROOT = BUILD / "nor-pipeline"
TARGET_NAME = "ezfomegade.gba"
TEST_ROM_NAME = "ATEST.GBA"
TEST_ROM_SIZE = 1326620  # owner's smaller NOR test file
SEED_FILESIZE = 0x200000
POLL_INTERVAL = 0.25

FAULT_SD = 0
FAULT_NOR_SEED = 1 << 16
FAULT_NOR_HOLD = 1 << 17
FAULT_NOR_HOLD_CHIP = 1 << 18

SCENARIOS = {
    "write": {"key": 10, "fault": FAULT_NOR_HOLD},
    "last-played-write": {"key": 16, "fault": FAULT_NOR_HOLD},
    "delete": {"key": 11, "fault": FAULT_NOR_SEED | FAULT_NOR_HOLD},
    "menu-walk": {"key": 14, "fault": FAULT_NOR_SEED},
    "boot-menu-walk": {"key": 15, "fault": 0},
    "format": {"key": 12, "fault": FAULT_NOR_SEED},
    "format-go": {"key": 13, "fault": FAULT_NOR_SEED | FAULT_NOR_HOLD_CHIP},
}


def import_boot_module():
    import importlib.util
    spec = importlib.util.spec_from_file_location(
        "de_boot_harness", ROOT / "scripts" / "build-boot-harness.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def make_test_rom(path):
    data = bytearray((i * 7 + 3) & 0xFF for i in range(TEST_ROM_SIZE))
    struct.pack_into("<I", data, 0, 0xEA00002E)  # entry branch
    data[0xA0:0xAC] = b"ATEST\x00\x00\x00\x00\x00\x00\x00"
    data[0xAC:0xB0] = b"ATST"
    data[0xB0:0xB2] = b"01"
    data[0xB2] = 0x96
    path.write_bytes(bytes(data))
    return data


def expected_art_pixel(sx, sy):
    r = sx * 31 // 119
    g = sy * 31 // 79
    b = (sx + sy) * 31 // 198
    return tuple((v << 3) | (v >> 2) for v in (r, g, b))


def make_art_bmp(path, invert=False):
    """120x80 RGB555 BMP (top-down, negative height, like the scraper
    packs the kernel loads raw) with the preview gradient pattern, so
    captures can be asserted pixel-for-pixel like the old oracle."""
    w, h = 120, 80
    stride = w * 2
    pixels = bytearray()
    for sy in range(h):
        for sx in range(w):
            r = sx * 31 // 119
            g = sy * 31 // 79
            b = (sx + sy) * 31 // 198
            color = (b << 10) | (g << 5) | r
            pixels += struct.pack("<H", color ^ 0x7FFF if invert else color)
    header = struct.pack("<2sIHHI", b"BM", 54 + len(pixels), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, w, -h, 1, 16, 0, len(pixels),
                       2835, 2835, 0, 0)
    path.write_bytes(header + info + bytes(pixels))


def build_sd_image(work):
    package = ROOT / TARGET_NAME
    if not package.exists():
        subprocess.run(["make", "-C", str(ROOT)], check=True)
    image = work / "sd.img"
    make_sd_image("fat32", 64, package, TARGET_NAME, False, image)
    rom = work / TEST_ROM_NAME
    make_test_rom(rom)
    art = work / "ATEST.bmp"
    make_art_bmp(art)
    for cmd in (
        ["mmd", "-o", "-i", str(image), "::/SYSTEM"],
        ["mmd", "-o", "-i", str(image), "::/SYSTEM/IMGS"],
        ["mcopy", "-o", "-i", str(image), str(rom), f"::{TEST_ROM_NAME}"],
        ["mcopy", "-o", "-i", str(image), str(art), "::/SYSTEM/IMGS/ATEST.bmp"],
    ):
        subprocess.run(cmd, check=True, capture_output=True)
    return image


def build_last_played_image(work, image):
    last_played_image = work / "last-played.img"
    copyfile(image, last_played_image)
    recent = work / "RECENT.TXT"
    recent.write_text(f"/{TEST_ROM_NAME}\n")
    other_art = work / "AAA.bmp"
    make_art_bmp(other_art, invert=True)
    for source, destination in (
        (recent, "::/SYSTEM/RECENT.TXT"),
        (work / TEST_ROM_NAME, "::/AAA.GBA"),
        (other_art, "::/SYSTEM/IMGS/AAA.bmp"),
    ):
        subprocess.run(["mcopy", "-o", "-i", str(last_played_image),
                        str(source), destination], check=True, capture_output=True)
    return last_played_image


def load_png(path):
    from PIL import Image
    img = Image.open(path).convert("RGB")
    assert img.size == (240, 160), f"capture {path}: {img.size}"
    return img


def px(img, x, y):
    return img.getpixel((x, y))


def dark_count(img, x0, x1, y):
    return sum(1 for x in range(x0, x1 + 1) if sum(px(img, x, y)) < 150)


def panel_present(img):
    """168x110 popup at (36,25): dark top frame row, clear interior pixel.

    Keep the probe left of centered text: "Deleting..." descenders can
    blacken the old center probe at (120,40), falsely hiding the panel.
    """
    if dark_count(img, 36, 203, 25) < 150:
        return False
    return sum(px(img, 50, 40)) > 600


def frame_uniform(img):
    """Check the title-box double frame and its one-pixel light gap."""
    def dark(y, threshold):
        return sum(1 for x in range(36, 204)
                   if sum(px(img, x, y)) < threshold)
    def brightness(x, y):
        return sum(px(img, x, y))
    checks = {
        "outer_top_dark": dark(25, 100) > 150,
        "top_gap_clear": dark(26, 500) < 10,
        "inner_top_dark": all(brightness(x, 27) == 0 for x in range(38, 202)),
        "inner_bottom_dark": all(brightness(x, 132) == 0 for x in range(38, 202)),
        "outer_bottom_dark": dark(134, 100) > 150,
        "outer_left_dark": sum(px(img, 36, y)[0] < 50
                               for y in range(25, 135)) > 100,
        "outer_right_dark": sum(px(img, 203, y)[0] < 50
                                for y in range(25, 135)) > 100,
        "left_gap_clear": brightness(37, 76) > 600,
        "inner_left_dark": brightness(38, 76) < 500,
        "top_left_gap_clear": (brightness(38, 26) > 600
                               and brightness(37, 27) > 600),
        "inner_corner_strokes_thin": (brightness(38, 27) < 500
                                      and brightness(39, 27) < 500
                                      and brightness(39, 28) > 600),
        "horizontal_rules_one_pixel": (
            brightness(190, 29) == brightness(190, 31)
            and brightness(190, 29) != brightness(190, 30)),
        "progress_band_frame_continuous": all(
            brightness(x, y) < limit
            for y in range(118, 126)
            for x, limit in ((36, 100), (38, 500), (201, 500), (203, 100))),
        "progress_band_gaps_clear": all(
            brightness(x, y) > 600
            for y in range(118, 126) for x in (37, 202)),
    }
    return {**checks, "uniform": all(checks.values())}


def art_match(img, invert=False):
    mismatches = 0
    chromatic = 0
    for dy in range(64):
        for dx in range(96):
            got = px(img, 72 + dx, 47 + dy)
            if max(got) - min(got) > 40:
                chromatic += 1
            sx, sy = dx * 120 // 96, dy * 80 // 64
            expected = expected_art_pixel(sx, sy)
            if invert:
                expected = tuple(255 - channel for channel in expected)
            if got != expected:
                mismatches += 1
    return {"mismatches": mismatches, "chromatic": chromatic}


def band_dark(img, x0, x1, y0, y1):
    return sum(1 for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)
               if sum(px(img, x, y)) < 250)


def art_present(img, invert=False):
    # Exact gradient match only: the file-menupopup's blue highlight row
    # is "chromatic" enough to false-positive a loose check.
    return art_match(img, invert)["mismatches"] < 50


def confirm_present(img):
    """The standard popup with its single confirmation centered vertically."""
    bounds = dark_text_bounds(img, 74, 86)
    if not bounds:
        return False
    left, right, top, bottom = bounds
    centre_x = (left + right) / 2.0
    centre_y = (top + bottom) / 2.0
    return (panel_present(img) and right - left >= 40
            and abs(centre_x - 120) <= 5 and abs(centre_y - 80) <= 5)


def formatting_present(img):
    """Require all three centered status lines, not the underlying menu."""
    if not panel_present(img):
        return False
    for y0, y1, min_width in ((46, 58, 80), (60, 72, 60), (74, 86, 55)):
        bounds = dark_text_bounds(img, y0, y1)
        if not bounds:
            return False
        left, right, _top, _bottom = bounds
        if right - left < min_width or abs((left + right) / 2.0 - 120) > 6:
            return False
    return True


def one_pixel_rules(img, x, y, h=13):
    pixels = [px(img, x, row) for row in range(y, y + h)]
    return (all(pixels[i] == pixels[i + 2] for i in range(h - 2))
            and all(pixels[i] != pixels[i + 1] for i in range(h - 1)))


def menu_walk_present(img):
    """Two vacated rows remain striped after the highlight reaches row 2."""
    if not panel_present(img):
        return False
    # The seeded first NOR title exposes five management actions at y=40,
    # 54, 68...; two scripted DOWN presses leave the highlight on y=68.
    restored = one_pixel_rules(img, 190, 40) and one_pixel_rules(img, 190, 54)
    selected = [px(img, 190, y) for y in range(68, 81)]
    return restored and len(set(selected)) == 1


def boot_menu_walk_present(img):
    """The GBA boot menu's old selection rows retain fine stripes."""
    if not panel_present(img):
        return False
    # Five boot options are centred at y=45, 59, 73...; two DOWN presses
    # leave the highlight at "Write to NOR clean" on y=73.
    restored = one_pixel_rules(img, 190, 45) and one_pixel_rules(img, 190, 59)
    selected = [px(img, 190, y) for y in range(73, 86)]
    return restored and len(set(selected)) == 1


def text_centre(img, y0, y1):
    bounds = dark_text_bounds(img, y0, y1)
    if not bounds:
        return None
    return (bounds[0] + bounds[1]) / 2.0


def text_centre_y(img, x0, x1, y0, y1):
    bounds = dark_text_bounds(img, y0, y1, x0, x1)
    if not bounds:
        return None
    return (bounds[2] + bounds[3]) / 2.0


def dark_text_bounds(img, y0, y1, x0=42, x1=198):
    """Bounding box of near-black glyphs, excluding panel frame and texture."""
    points = [(x, y) for y in range(y0, y1 + 1)
              for x in range(x0, x1 + 1) if sum(px(img, x, y)) < 100]
    if not points:
        return None
    xs, ys = zip(*points)
    return min(xs), max(xs), min(ys), max(ys)


class MgbaRun:
    def __init__(self, rom, work):
        self.work = work
        self.env = dict(os.environ)
        self.env["SDL_AUDIODRIVER"] = "dummy"
        self.env["SDL_VIDEODRIVER"] = "x11"
        self.proc = subprocess.Popen(
            [os.environ.get("MGBA_BIN", "/usr/games/mgba"), "-1", str(rom)],
            cwd=str(work), env=self.env,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.window = None
        self.shot_seq = 0
        deadline = time.monotonic() + 25
        while time.monotonic() < deadline and self.window is None:
            try:
                out = subprocess.check_output(
                    ["xdotool", "search", "--onlyvisible", "--pid",
                     str(self.proc.pid)], text=True, timeout=10).split()
            except Exception:
                out = []
            if out:
                self.window = out[0]
            else:
                time.sleep(0.25)
        if self.window is None:
            self.stop()
            raise SystemExit("mgba window not found under Xvfb")

    def screenshot(self):
        for old in self.work.glob("*.png"):
            if old.name.startswith("rom-") or "-20" in old.name:
                old.unlink()
        subprocess.run(["xdotool", "key", "--window", self.window, "F12"],
                       check=True, timeout=10)
        deadline = time.monotonic() + 10
        found = None
        while time.monotonic() < deadline:
            shots = [p for p in self.work.glob("*.png")
                     if p.name.startswith("rom-")]
            if shots:
                candidate = max(shots, key=lambda p: p.stat().st_mtime_ns)
                size = candidate.stat().st_size
                time.sleep(0.15)
                # A mostly-solid early screen legitimately compresses to
                # ~500 bytes; completeness (stable size + IEND trailer)
                # is the real acceptance test, not an arbitrary floor.
                if (size >= 50 and candidate.stat().st_size == size
                        and candidate.read_bytes()[-12:-8] == b"\x00\x00\x00\x00"
                        and candidate.read_bytes()[-8:-4] == b"IEND"):
                    found = candidate
                    break
            time.sleep(0.1)
        if found is None:
            raise SystemExit("mgba F12 screenshot did not appear")
        self.shot_seq += 1
        dest = self.work / f"seq-{self.shot_seq:03d}.png"
        # Keep one failure-diagnostic frame rather than accumulating hundreds
        # of nearly identical screenshots during a timed wait.
        for old in self.work.glob("seq-*.png"):
            old.unlink()
        data = found.read_bytes()
        dest.write_bytes(data)
        found.unlink()
        return load_png(dest)

    def release_hold(self):
        # XTest keydown/keyup to the focused window, held for several
        # frames: a bare `xdotool key --window` pulse can fall between
        # emulator frames and never reach REG_KEYINPUT. This mirrors
        # record-menu-walkthrough.py, which drives mGBA the same way.
        # Pulses repeat until the panel actually clears: a pulse sent
        # before the mock hold starts polling is simply missed, and
        # the first pulse may instead land in the still-open file
        # menu (where A is the action that starts the write at all).
        subprocess.run(["xdotool", "windowfocus", "--sync", self.window],
                       timeout=10, capture_output=True)
        subprocess.run(["xdotool", "windowactivate", "--sync", self.window],
                       timeout=10, capture_output=True)
        for _ in range(40):
            for key in ("x", "z"):
                subprocess.run(["xdotool", "keydown", key],
                               timeout=10, capture_output=True)
                time.sleep(0.3)
                subprocess.run(["xdotool", "keyup", key],
                               timeout=10, capture_output=True)
                time.sleep(0.2)
            if not panel_present(self.screenshot()):
                return

    def stop(self):
        # Clean quit first so mGBA flushes the SRAM save file holding
        # the NOR mock counters; a hard kill leaves it empty.
        import signal
        if self.proc.poll() is None and self.window is not None:
            try:
                subprocess.run(["xdotool", "key", "--window", self.window,
                                "Escape"], timeout=10, capture_output=True)
                self.proc.wait(timeout=4)
            except (OSError, subprocess.TimeoutExpired):
                pass
        if self.proc.poll() is None:
            self.proc.send_signal(signal.SIGINT)
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.terminate()
                try:
                    self.proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    self.proc.kill()
                    self.proc.wait(timeout=6)


def read_sav_counters(work):
    sav = work / "rom.sav"
    if not sav.exists():
        return None
    data = sav.read_bytes()
    if len(data) < 32:
        return {"sav_bytes": len(data)}
    words = struct.unpack_from("<8I", data, 0)
    if words[0] != 0x31524F4E:
        return {"magic": words[0]}
    names = ("erase_calls", "program_calls", "program_bytes",
             "chip_erase_calls", "hold_state", "catalog_saves")
    return dict(zip(names, words[1:7]))


def run_scenario(name, payload, sd_image, timeout):
    scenario_started = time.monotonic()
    cfg = SCENARIOS[name]
    work = OUT_ROOT / name
    work.mkdir(parents=True, exist_ok=True)
    for stale in work.glob("*"):
        if stale.is_file():
            stale.unlink()
    (work / "rom.sav").write_bytes(bytes(32768))
    packed = 7 | (0xA << 8) | (1 << 16)
    rom = assemble_boot_rom(payload, sd_image, packed, cfg["key"],
                            fault_word=FAULT_SD | cfg["fault"])
    rom_path = work / "rom.gba"
    rom_path.write_bytes(rom)
    print(f"[{name}] rom {len(rom)} bytes sha256 "
          f"{hashlib.sha256(rom).hexdigest()[:12]}", flush=True)
    run = MgbaRun(rom_path, work)
    summary = {"scenario": name, "captures": {}}
    try:
        if name in ("write", "last-played-write"):
            final = wait_for(run, lambda im: panel_present(im) and (
                art_present(im) or (name == "last-played-write" and
                                    art_present(im, invert=True))),
                timeout)
            summary["captures"]["write-panel"] = "write-panel.png"
            final.save(work / "write-panel.png")
            summary["write_panel"] = {"frame": frame_uniform(final),
                                      "art": art_match(final)}
            run.release_hold()
            wait_for(run, lambda im: not panel_present(im), timeout)
            run.screenshot().save(work / "write-done.png")
            summary["captures"]["write-done"] = "write-done.png"
        elif name == "delete":
            wait_for(run, lambda im: panel_present(im) and art_present(im), timeout)
            final = run.screenshot()
            final.save(work / "delete-panel.png")
            summary["captures"]["delete-panel"] = "delete-panel.png"
            summary["delete_panel"] = {"frame": frame_uniform(final),
                                       "art": art_match(final)}
            run.release_hold()
            wait_for(run, lambda im: not panel_present(im), timeout)
            run.screenshot().save(work / "delete-done.png")
            summary["captures"]["delete-done"] = "delete-done.png"
        elif name == "format":
            wait_for(run, confirm_present, timeout)
            final = run.screenshot()
            final.save(work / "format-confirm.png")
            summary["captures"]["format-confirm"] = "format-confirm.png"
            summary["format_confirm"] = {
                "frame": frame_uniform(final),
                "text_centre_x": text_centre(final, 74, 86),
                "text_centre_y": text_centre_y(final, 70, 170, 74, 86)}
            # Settled confirmation: no release; the runner stops here.
        elif name == "menu-walk":
            final = wait_for(run, menu_walk_present, timeout)
            final.save(work / "menu-walk.png")
            summary["captures"]["menu-walk"] = "menu-walk.png"
            summary["menu_walk"] = {
                "frame": frame_uniform(final),
                "row_40_one_pixel_rules": one_pixel_rules(final, 190, 40),
                "row_54_one_pixel_rules": one_pixel_rules(final, 190, 54),
                "row_68_selected_uniform": len({
                    px(final, 190, y) for y in range(68, 81)}) == 1,
            }
        elif name == "boot-menu-walk":
            final = wait_for(run, boot_menu_walk_present, timeout)
            final.save(work / "boot-menu-walk.png")
            summary["captures"]["boot-menu-walk"] = "boot-menu-walk.png"
            summary["boot_menu_walk"] = {
                "frame": frame_uniform(final),
                "row_45_one_pixel_rules": one_pixel_rules(final, 190, 45),
                "row_59_one_pixel_rules": one_pixel_rules(final, 190, 59),
                "row_73_selected_uniform": len({
                    px(final, 190, y) for y in range(73, 86)}) == 1,
            }
        elif name == "format-go":
            # The separate "format" scenario captures the stable confirmation.
            # This scripted scenario advances through it and holds chip erase.
            final = wait_for(run, formatting_present, timeout)
            final.save(work / "formatting-panel.png")
            summary["captures"]["formatting-panel"] = "formatting-panel.png"
            summary["formatting_panel"] = {"frame": frame_uniform(final)}
            run.release_hold()
            wait_for(run, lambda im: not panel_present(im), timeout)
            run.screenshot().save(work / "format-done.png")
            summary["captures"]["format-done"] = "format-done.png"
    finally:
        run.stop()
    summary["sav_counters"] = read_sav_counters(work)
    (work / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    elapsed = time.monotonic() - scenario_started
    print(f"[{name}] elapsed={elapsed:.1f}s {json.dumps(summary)}", flush=True)
    return summary


def wait_for(run, predicate, timeout):
    """Poll F12 screenshots until predicate holds on two in a row."""
    deadline = time.monotonic() + timeout
    streak = 0
    while time.monotonic() < deadline:
        img = run.screenshot()
        if predicate(img):
            streak += 1
            if streak >= 2:
                return img
        else:
            streak = 0
        time.sleep(POLL_INTERVAL)
    raise SystemExit(f"scenario timed out after {timeout}s "
                     f"(last capture run seq kept in {run.work})")


def check_summary(name, summary):
    errors = []
    counters = summary.get("sav_counters") or {}
    expected_counters = None
    if name in ("write", "last-played-write"):
        art = (summary.get("write_panel") or {}).get("art") or {}
        if art.get("mismatches") != 0:
            errors.append(f"write art mismatches: {art}")
        block_size = 0x20000
        blocks = -(-TEST_ROM_SIZE // block_size)
        # Empty catalog at boot: one initialization, then one title commit.
        expected_counters = dict(erase_calls=blocks, program_calls=blocks,
                                 program_bytes=blocks * block_size,
                                 chip_erase_calls=0, hold_state=2, catalog_saves=2)
    elif name == "delete":
        art = (summary.get("delete_panel") or {}).get("art") or {}
        if art.get("mismatches") != 0:
            errors.append(f"delete art mismatches: {art}")
        expected_counters = dict(erase_calls=SEED_FILESIZE // 0x20000,
                                 program_calls=0, program_bytes=0,
                                 chip_erase_calls=0, hold_state=2, catalog_saves=1)
    elif name == "menu-walk":
        menu = summary.get("menu_walk") or {}
        if not all(menu.get(key) for key in (
                "row_40_one_pixel_rules", "row_54_one_pixel_rules",
                "row_68_selected_uniform")):
            errors.append(f"selection row restoration failed: {menu}")
    elif name == "boot-menu-walk":
        menu = summary.get("boot_menu_walk") or {}
        if not all(menu.get(key) for key in (
                "row_45_one_pixel_rules", "row_59_one_pixel_rules",
                "row_73_selected_uniform")):
            errors.append(f"game boot menu row restoration failed: {menu}")
    elif name == "format-go":
        expected_counters = dict(erase_calls=0, program_calls=0, program_bytes=0,
                                 chip_erase_calls=1, hold_state=2, catalog_saves=1)
    if expected_counters is not None and counters != expected_counters:
        errors.append(f"NOR counters: expected {expected_counters}, got {counters}")
    panel_key = {"write": "write_panel", "last-played-write": "write_panel",
                 "delete": "delete_panel", "format": "format_confirm",
                 "format-go": "formatting_panel"}.get(name, name.replace("-", "_"))
    probe = (summary.get(panel_key) or {}).get("frame") or {}
    if not probe.get("uniform"):
        errors.append(f"{panel_key} frame not uniform: {probe}")
    if name == "format":
        confirmation = summary.get("format_confirm") or {}
        centre_x = confirmation.get("text_centre_x")
        centre_y = confirmation.get("text_centre_y")
        if centre_x is None or abs(centre_x - 120) > 4:
            errors.append(f"confirm text centre x {centre_x} != 120")
        if centre_y is None or abs(centre_y - 80) > 5:
            errors.append(f"confirm text centre y {centre_y} != 80")
    return errors


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenarios", nargs="*",
                        metavar="{" + ",".join(SCENARIOS) + "}")
    parser.add_argument("--keep-going", action="store_true")
    parser.add_argument("--timeout", type=float, default=300,
                        help="seconds per screen wait (default: 300)")
    args = parser.parse_args(argv)
    if not args.scenarios:
        args.scenarios = ["write", "last-played-write"]
    invalid = [name for name in args.scenarios if name not in SCENARIOS]
    if invalid:
        parser.error("unknown scenario(s): " + ", ".join(invalid))
    return args


def main():
    args = parse_args()
    OUT_ROOT.mkdir(parents=True, exist_ok=True)
    module = import_boot_module()
    started = time.monotonic()
    payload = module.build_payload()
    print(f"payload {len(payload)} bytes built in "
          f"{time.monotonic() - started:.1f}s", flush=True)
    started = time.monotonic()
    sd_image = build_sd_image(OUT_ROOT)
    print(f"64 MiB FAT32 fixture ready in "
          f"{time.monotonic() - started:.1f}s", flush=True)

    failures = []
    for name in args.scenarios:
        image = (build_last_played_image(OUT_ROOT, sd_image)
                 if name == "last-played-write" else sd_image)
        summary = run_scenario(name, payload, image, args.timeout)
        errors = check_summary(name, summary)
        for error in errors:
            print(f"[{name}] ASSERT: {error}", flush=True)
        if errors:
            failures.append(name)
            if not args.keep_going:
                break
    if failures:
        raise SystemExit(f"NOR pipeline assertions failed: {failures}")
    print("NOR pipeline captures complete "
          "(software evidence only, no hardware claim).")


if __name__ == "__main__":
    main()
