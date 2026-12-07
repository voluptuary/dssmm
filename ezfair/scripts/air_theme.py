"""Generate the DSSMM AIR skin for the stock AIR bitmap renderer.

Page backgrounds are ported from the OMEGA DE lane's tracked artwork
(ezfomegade/images/blank/SD_LIST.bmp and NOR.bmp, plus the Pale Blue
accent strip in ezfomegade/images/pale_blue/pale_blue.bmp), converted
losslessly to PNG under images/bg/. DE's blank set is its Light theme
background set; the Pale Blue strip is the default accent. Page titles
are baked with the kernel's own 6x12 ASC font, matching the runtime
clock/counter text;
the HELP slot carries DE's SD_VERTICAL background for the vertical
carousel, and the SET slot carries DE's SET panes for the two-pane
Settings layout. One background panel serves every accent: the Start and
Settings headers generate their top-bar gradient from the runtime
accent color at draw time (the SuperFW method), so no per-accent
background variants are stored. Runtime theme/accent colors still tint code-drawn
elements; DE artwork pixels are not palette-remapped (the ported art
contains none of the flat-skin colors AirAppearance_Pixel remaps).
"""
import re
import struct
from pathlib import Path

from PIL import Image, ImageDraw

from image_bin_tool import COLOR_NAMES, REGIONS, encode_image, rgb_to_bgr555

INK = (16, 32, 49)
BODY = (24, 49, 74)
ACCENT = (115, 222, 255)
WHITE = (255, 255, 255)
SELECTION = (16, 82, 140)
BG_DIR = Path(__file__).resolve().parents[1] / "images" / "bg"

# Baked page titles use the kernel's own 6x12 ASC font (source/asc126.h),
# drawn exactly like DrawHZText12 (bit 7 = leftmost column, 6px advance),
# so baked titles match the runtime-drawn clock/counters pixel-for-pixel.
_asc_text = (BG_DIR.parent.parent / "source" / "asc126.h").read_text(encoding="latin1")
ASC_DATA = [int(v, 16) for v in re.findall(
    r"0x[0-9a-fA-F]+", re.search(r"ASC_DATA\[\] = \{(.*?)\};", _asc_text, re.S).group(1))][:1536]


def draw_title(image, title):
    px = image.load()
    for index, char in enumerate(title):
        base = ord(char) * 12
        for row in range(12):
            bits = ASC_DATA[base + row]
            for col in range(8):
                if bits & (0x80 >> col):
                    px[7 + index * 6 + col, 4 + row] = WHITE


def de_page(image_name, title):
    """DE background plus the Pale Blue strip, with the page title baked in."""
    image = Image.open(BG_DIR / image_name).convert("RGB")
    strip = Image.open(BG_DIR / "pale_blue.png").convert("RGB")
    image.paste(strip, (0, 0))
    draw_title(image, title)
    return image


def apply_theme(base):
    """Replace only known AIR UI slots. The manuals, icons and FPGA remain in place."""
    assets = bytearray(base)
    images = {
        "SD": de_page("SD_LIST.png", "SD CARD"),
        "NOR": de_page("NOR.png", "NOR FLASH"),
        "RECENTLY": de_page("SD_LIST.png", ""),
        "SET": de_page("SET.png", "SETTINGS"),
        # HELP slot carries DE's vertical-carousel background; the firmware
        # Help page draws on the SD-list texture instead.
        "HELP": de_page("SD_VERTICAL.png", "SD CARD"),
        # The stock header leaves this slot undefined; DE's horizontal
        # carousel background (grid plus caption box) lives there.
        "help_reserved": de_page("SD_HORIZONTAL.png", "SD CARD"),
    }

    with Image.open(Path(__file__).resolve().parents[1] / "images" / "SPLASH.png") as splash:
        images["splash"] = splash.convert("RGB")

    menu = Image.new("RGB", (128, 110), (232, 237, 242))
    draw = ImageDraw.Draw(menu)
    draw.rectangle((0, 0, 127, 109), outline=INK, width=2)
    draw.rectangle((3, 3, 124, 106), outline=ACCENT)
    images["MENU"] = menu

    for region in REGIONS:
        image = images.get(region["name"])
        if image is not None:
            offset, size = region["offset"], region["size"]
            if "w" in region and image.size != (region["w"], region["h"]):
                raise ValueError(f'{region["name"]}: theme dimensions do not match AIR layout')
            assets[offset:offset + size] = encode_image(image)

    colors = {
        "gl_color_text": INK,
        "gl_color_selectBG_sd": SELECTION,
        "gl_color_selectBG_nor": SELECTION,
        "gl_color_MENU_btn": BODY,
        "gl_color_selected": ACCENT,
        "gl_color_btn_clean": BODY,
    }
    for name, offset in COLOR_NAMES:
        if name in colors:
            struct.pack_into("<H", assets, offset, rgb_to_bgr555(*colors[name]))
    return bytes(assets)
