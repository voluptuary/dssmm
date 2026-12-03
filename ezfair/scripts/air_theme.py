"""Generate the DSSMM AIR skin for the stock AIR bitmap renderer."""
import struct

from PIL import Image, ImageDraw, ImageFont

from image_bin_tool import COLOR_NAMES, REGIONS, encode_image, rgb_to_bgr555

INK = (16, 32, 49)
BODY = (24, 49, 74)
STRIPE = (32, 57, 82)
EDGE = (57, 90, 115)
ACCENT = (115, 222, 255)
WHITE = (255, 255, 255)
SELECTION = (16, 82, 140)
# Use Pillow's bundled bitmap font on both old and new versions.
FONT = getattr(ImageFont, "load_default_imagefont", ImageFont.load_default)()


def page(label, rows=False):
    image = Image.new("RGB", (240, 160), BODY)
    draw = ImageDraw.Draw(image)
    draw.rectangle((0, 0, 239, 17), fill=INK)
    draw.line((0, 18, 239, 18), fill=ACCENT)
    draw.line((0, 19, 239, 19), fill=EDGE)
    if rows:
        for top in range(34, 160, 28):
            draw.rectangle((0, top, 239, top + 13), fill=STRIPE)
    draw.text((5, 2), label, fill=WHITE, font=FONT)
    return image


def apply_theme(base):
    """Replace only known AIR UI slots. The manuals, icons and FPGA remain in place."""
    assets = bytearray(base)
    images = {
        "SD": page("SD CARD", rows=True),
        "NOR": page("NOR FLASH", rows=True),
        "RECENTLY": page("RECENT GAMES", rows=True),
        "SET": page("SETTINGS"),
        "HELP": page("HELP"),
    }

    splash = Image.new("RGB", (240, 160), (214, 239, 255))
    draw = ImageDraw.Draw(splash)
    draw.rounded_rectangle((30, 56, 209, 143), radius=12, fill=INK, outline=EDGE, width=2)
    draw.rounded_rectangle((46, 66, 193, 98), radius=4, fill=BODY)
    draw.rounded_rectangle((46, 102, 193, 134), radius=4, fill=BODY)
    for y, label, color in ((82, "DS STYLE MERKIN'S MIX", WHITE), (118, "EZ-FLASH AIR", ACCENT)):
        left, top, right, bottom = draw.textbbox((0, 0), label, font=FONT)
        draw.text((120 - (left + right) // 2, y - (top + bottom) // 2),
                  label, fill=color, font=FONT)
    images["splash"] = splash

    menu = Image.new("RGB", (128, 110), INK)
    draw = ImageDraw.Draw(menu)
    draw.rectangle((0, 0, 127, 109), outline=ACCENT)
    draw.rectangle((2, 2, 125, 107), outline=EDGE)
    images["MENU"] = menu

    for region in REGIONS:
        image = images.get(region["name"])
        if image is not None:
            offset, size = region["offset"], region["size"]
            if image.size != (region["w"], region["h"]):
                raise ValueError(f'{region["name"]}: theme dimensions do not match AIR layout')
            assets[offset:offset + size] = encode_image(image)

    colors = {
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
