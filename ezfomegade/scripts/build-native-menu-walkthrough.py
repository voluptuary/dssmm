#!/usr/bin/env python3
"""Build the walkthrough fixture ROM (tests/native-menu-walkthrough.c).

Stages decoded artwork for the production windows in one continuous natural
session: Start last-played Title art (120x80), game Box art (80x80), custom
folder Box art from the release folder-art.zip (Videos uses the custom "V"
thumb), and all movie-art Box entries for the Videos folder.  Artwork is
emitted as C arrays consumed through the fixture's BMP f_open seam, the same
seam family native-menu-preview.c uses; no kernel source is modified.
"""
import argparse
import hashlib
import json
import shutil
import struct
import subprocess
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
repo = root.parent

GAMES = [
    {"name": "Tiny Digger (USA).gba", "slug": "tiny-digger"},
    {"name": "Dino Splash (USA).gba", "slug": "dino-splash"},
    {"name": "Solar Knight (USA).gba", "slug": "solar-knight"},
    {"name": "Cyber Fox (USA).nes", "slug": "cyber-fox"},
    {"name": "Space Marauder (USA).gbc", "slug": "space-marauder"},
]
FOLDERS = ("Game Boy", "NES", "PC Engine", "Game Gear", "Videos", "Music")
MOVIES = (
    "300", "Blade Runner", "Death to Smoochy",
    "Fear and Loathing in Las Vegas", "Fight Club",
    "Monty Python and the Holy Grail", "Pulp Fiction",
    "V for Vendetta", "Watchmen",
)

p = argparse.ArgumentParser()
p.add_argument("--art-dir", type=Path, default=repo / "docs/media/game-art")
p.add_argument("--folder-art-archive", type=Path, default=repo / ".release-assets/folder-art.zip")
p.add_argument("--movie-art-dir", type=Path, default=repo / "docs/media/movie-art/IMGS2")
p.add_argument("--records", choices=("games", "movies"), default="games",
               help="file-record pack pre-written at the PSRAM tail window (mGBA ROM is read-only, so record stores do not persist; the pack is the record list, as in build-native-menu-preview.py)")
p.add_argument("--mode", choices=("G", "M", "R", "H", "T", "V", "F", "L", "S"), default="G",
               help="fixture boot mode byte at ROM offset 0xff0500: G=full flow from Start, M=boot into Videos movies, R=boot at SD root on Videos, H/T/V/F/L/S=carousels-tour views (horizontal box/title, vertical box, folders, list-art, list)")
a = p.parse_args()

preview = root / "build-walkthrough"
preview.mkdir(exist_ok=True)


def rgb555_png(path, size, sentinel=False):
    # Loader-path encoding (sentinel=False): transparency is stored as
    # 0x0000 and opaque black as 0x0001 -- the fixture seam marks served
    # BMPs DST1, and the loader tags every 0x0000 pixel transparent
    # (0x8000 sentinel) while leaving 0x0001 opaque near-black untouched.
    # Direct-seed encoding (sentinel=True): transparency is stored as the
    # 0x8000 sentinel and opaque black as 0x0000, for ScaleThumbToBox
    # seeding paths (list-art slot, Start thumb) that bypass loader
    # tagging and key transparency on the sentinel value itself.
    from PIL import Image
    image = Image.open(path).convert("RGBA")
    if image.size == (240, 160) and size == (120, 80):
        image = image.resize(size, Image.Resampling.LANCZOS)
    assert image.size == size, (path, image.size, size)

    def px(r, g, b, alpha):
        if alpha < 128:
            return 0x8000 if sentinel else 0
        value = (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)
        return value if value else (0 if sentinel else 1)

    return ",".join(str(px(r, g, b, alpha)) for r, g, b, alpha in image.getdata())


def rgb555_bmp(data, label):
    assert data[:2] == b"BM", label
    width, height, planes, bpp, compression = struct.unpack_from("<iiHHI", data, 18)
    assert (width, height, planes, bpp, compression) == (80, -80, 1, 16, 0), (label, width, height)
    offset = struct.unpack_from("<I", data, 10)[0]
    pixels = struct.unpack_from("<" + str(width * 80) + "H", data, offset)
    if data[6:10] != b"DST1":
        # No DST1 marker in the source: 0x0000 is opaque black (e.g. the
        # Game Gear wordmark). Nudge it to 0x0001 so the loader's DST1
        # transparency tagging cannot punch holes in it. DST1 sources
        # keep 0x0000 = transparent padding, tagged by the loader.
        pixels = tuple(1 if pixel == 0 else pixel for pixel in pixels)
    return ",".join(str(pixel) for pixel in pixels)


def c_array(name, values):
    return "static const u16 %s[%d][%d]={" % (name, len(values), len(values[0].split(","))) + ",".join(
        "{" + v + "}" for v in values) + "};\n"


art = ""
art += "static const char *const walk_game_names[]={%s};\n" % ",".join(
    '"%s"' % g["name"] for g in GAMES)
art += "static const char *const walk_folder_names[]={%s};\n" % ",".join(
    '"%s"' % f for f in FOLDERS)
art += "static const char *const walk_movie_names[]={%s};\n" % ",".join(
    '"%s.agv"' % m for m in MOVIES)
art += "static const char *const walk_movie_stems[]={%s};\n" % ",".join(
    '"%s"' % m for m in MOVIES)
art += "#define WALK_GAME_COUNT %d\n" % len(GAMES)
art += "#define WALK_FOLDER_COUNT %d\n" % len(FOLDERS)
art += "#define WALK_MOVIE_COUNT %d\n" % len(MOVIES)

art += c_array("walk_game_box_pixels",
               [rgb555_png(a.art_dir / (g["slug"] + "-box.png"), (80, 80)) for g in GAMES])
art += c_array("walk_game_title_pixels",
               [rgb555_png(a.art_dir / (g["slug"] + "-title.png"), (120, 80)) for g in GAMES])
art += c_array("walk_game_box_pixels_sentinel",
               [rgb555_png(a.art_dir / (g["slug"] + "-box.png"), (80, 80), sentinel=True) for g in GAMES])
art += c_array("walk_game_title_pixels_sentinel",
               [rgb555_png(a.art_dir / (g["slug"] + "-title.png"), (120, 80), sentinel=True) for g in GAMES])

with zipfile.ZipFile(a.folder_art_archive) as archive:
    folder_values = []
    for folder_name in FOLDERS:
        entry = "SYSTEM/IMGS2/CUSTOM/" + folder_name + ".bmp"
        if entry not in archive.namelist():
            # Folders without dedicated art use their first-letter thumb;
            # Videos therefore uses the custom "V" folder thumb.
            entry = "SYSTEM/IMGS2/CUSTOM/" + folder_name[0].upper() + ".bmp"
        folder_values.append(rgb555_bmp(archive.read(entry), entry))
art += c_array("walk_folder_box_pixels", folder_values)

art += c_array("walk_movie_box_pixels",
               [rgb555_bmp((a.movie_art_dir / (m + ".bmp")).read_bytes(), m) for m in MOVIES])

(preview / "walkthrough-artwork.h").write_text(art)

files = [p.name for directory in ("source", "source/ff15")
         for p in (root / directory).glob("*.c") if p.name != "ezkernelnew.c"]
files.append("native-menu-walkthrough.c")
(root / "build").mkdir(exist_ok=True)
obj = preview / "native-menu-walkthrough.o"
if obj.exists():
    obj.unlink()
subprocess.run(
    ["make", "-j2", "BUILD=build-walkthrough", "TARGET=native-walkthrough",
     "KERNEL_SIZE_LIMIT=16777216", "SOURCES=source source/ff15 tests",
     "CFILES=" + " ".join(files)],
    cwd=root, check=True)
for suffix in ("elf", "gba"):
    shutil.copy2(root / ("native-walkthrough." + suffix), root / ("build/native-walkthrough." + suffix))
rom = root / "build/native-walkthrough.gba"
data = bytearray(rom.read_bytes())
# The kernel keeps its file-record list in a PSRAM tail window at ROM offset
# 0xff0000.  mGBA backs that window with the ROM file and ignores writes to
# it, so (as build-native-menu-preview.py does) the records themselves are
# pre-written into the image: 120-byte FM_FILE_FS packs (filename, size,
# empty altname so identity == filename, flags=0).  The fixture's boot-mode
# byte lives at 0xff0500, after the pack area.
if a.records == "games":
    pack_names = [g["name"] for g in GAMES]
else:
    pack_names = [m + ".agv" for m in MOVIES]
if len(data) < 0xff0000:
    data += b"\xff" * (0xff0000 - len(data))
for pack_name in pack_names:
    data += struct.pack("<100sI13sB2x", pack_name.encode(), 32768, b"", 0)
data += b"\xff" * max(0, (0xff0000 + 0x600) - len(data))
data[0xff0500] = ord(a.mode)
rom.write_bytes(data)
(root / "build/native-walkthrough.json").write_text(json.dumps({
    "fixture": "production Start/Settings windows + production horizontal carousel motion path; seeded records/artwork seams (native-menu-walkthrough.c)",
    "games": [g["name"] for g in GAMES],
    "folders": list(FOLDERS),
    "movies": [m + ".agv" for m in MOVIES],
    "language": "English (US)",
    "records_pack": a.records,
    "boot_mode": a.mode,
    "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip(),
    "source_dirty": bool(subprocess.check_output(["git", "status", "--porcelain", "--", "."], cwd=root, text=True).strip()),
    "renderer": "actual project kernel translation unit; deterministic clock and seeded directory/artwork seams",
    "limits": "visual walkthrough capture only; no flash/save/SD protocol qualification",
    "sha256": hashlib.sha256(data).hexdigest()}, indent=2) + "\n")
print(rom)
