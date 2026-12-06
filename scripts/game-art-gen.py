import os
import random
from PIL import Image, ImageDraw, ImageFont

# (aspect_w, aspect_h, trade_dress_style)
CONSOLES = {
    "nes":  (1.0, 1.40, "nes_blackbox"),
    "sms":  (1.0, 1.42, "sms_grid"),
    "gb":   (1.0, 1.00, "gb_stripe"),
    "gbc":  (1.0, 1.00, "gbc_banner"),
    "gg":   (1.0, 1.38, "gg_purple"),
    "ngpc": (1.0, 1.24, "ngpc_silver"),
    "tg16": (1.0, 1.40, "tg16_orange"),
    "gba":  (1.0, 1.00, "gba_side"),
}

# 3 generic fictional titles per console: (slug, line1, line2, art_theme, palette)
GAMES = {
    "nes": [
        ("astro_knight", "ASTRO", "KNIGHT", "space", ((18, 22, 54), (235, 80, 50), (245, 210, 70))),
        ("dungeon_crest", "DUNGEON", "CREST", "castle", ((42, 24, 58), (190, 60, 90), (110, 220, 170))),
        ("turbo_rally", "TURBO", "RALLY", "racer", ((20, 45, 70), (240, 140, 30), (240, 240, 245))),
    ],
    "sms": [
        ("cyber_falcon", "CYBER", "FALCON", "mecha", ((26, 48, 92), (45, 130, 225), (235, 195, 55))),
        ("island_quest", "ISLAND", "QUEST", "island", ((24, 68, 96), (45, 175, 105), (245, 200, 55))),
        ("star_lance", "STAR", "LANCE", "space", ((22, 28, 68), (235, 95, 45), (110, 215, 245))),
    ],
    "gb": [
        ("pocket_quest", "POCKET", "QUEST", "castle", ((155, 188, 15), (48, 98, 48), (15, 56, 15))),
        ("solar_block", "SOLAR", "BLOCK", "racer", ((139, 172, 15), (48, 98, 48), (15, 56, 15))),
        ("tiny_drifter", "TINY", "DRIFTER", "island", ((155, 188, 15), (48, 98, 48), (15, 56, 15))),
    ],
    "gbc": [
        ("prism_beasts", "PRISM", "BEASTS", "island", ((255, 210, 45), (225, 50, 75), (45, 145, 235))),
        ("chroma_blade", "CHROMA", "BLADE", "castle", ((65, 45, 140), (50, 205, 175), (250, 185, 55))),
        ("neon_kart", "NEON", "KART", "racer", ((25, 30, 60), (255, 75, 155), (60, 225, 255))),
    ],
    "gg": [
        ("volt_runner", "VOLT", "RUNNER", "racer", ((45, 25, 85), (220, 45, 135), (65, 205, 245))),
        ("crystal_maze", "CRYSTAL", "MAZE", "castle", ((35, 20, 70), (165, 65, 220), (245, 215, 80))),
        ("iron_fleet", "IRON", "FLEET", "space", ((30, 35, 75), (230, 85, 65), (120, 230, 180))),
    ],
    "ngpc": [
        ("king_of_fists", "KING OF", "FISTS", "mecha", ((28, 55, 115), (230, 55, 55), (245, 205, 65))),
        ("card_legends", "CARD", "LEGENDS", "castle", ((35, 75, 130), (240, 150, 40), (235, 240, 250))),
        ("pocket_squad", "POCKET", "SQUAD", "racer", ((45, 65, 85), (110, 175, 75), (235, 200, 75))),
    ],
    "tg16": [
        ("stone_hopper", "STONE", "HOPPER", "island", ((240, 105, 25), (30, 30, 35), (250, 220, 70))),
        ("blazing_core", "BLAZING", "CORE", "space", ((20, 20, 28), (245, 110, 30), (80, 195, 245))),
        ("shadow_clan", "SHADOW", "CLAN", "mecha", ((30, 25, 35), (225, 55, 45), (245, 185, 55))),
    ],
    "gba": [
        ("golden_crest", "GOLDEN", "CREST", "castle", ((40, 35, 95), (235, 175, 45), (85, 195, 235))),
        ("mech_tactics", "MECH", "TACTICS", "mecha", ((30, 45, 75), (225, 70, 55), (225, 235, 245))),
        ("apex_circuit", "APEX", "CIRCUIT", "racer", ((25, 30, 45), (50, 185, 240), (245, 95, 50))),
    ],
}


def fit_box(aspect_w: float, aspect_h: float, max_w: int = 80, max_h: int = 80) -> tuple[int, int]:
    ratio = aspect_w / aspect_h
    if ratio >= 1.0:
        w = max_w
        h = max(1, round(max_w / ratio))
    else:
        h = max_h
        w = max(1, round(max_h * ratio))
    return w, h


def draw_scene(
    draw: ImageDraw.ImageDraw,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    theme: str,
    pal: tuple,
    seed: int,
) -> None:
    rng = random.Random(seed)
    c_bg, c_pri, c_sec = pal
    draw.rectangle([x0, y0, x1, y1], fill=c_bg)
    w, h = x1 - x0, y1 - y0
    cx, cy = x0 + w // 2, y0 + h // 2

    if theme == "space":
        for _ in range(20):
            sx = rng.randint(x0 + 2, max(x0 + 2, x1 - 2))
            sy = rng.randint(y0 + 2, max(y0 + 2, y1 - 2))
            draw.point((sx, sy), fill=(255, 255, 255))
        r = max(4, min(w, h) // 5)
        draw.ellipse([cx - r, cy - r, cx + r, cy + r], fill=c_pri)
        draw.polygon(
            [(cx, max(y0 + 3, cy - r - 5)), (cx - 6, min(y1 - 3, cy + r + 5)), (cx + 6, min(y1 - 3, cy + r + 5))],
            fill=c_sec,
        )
    elif theme == "castle":
        draw.rectangle([x0, cy + h // 5, x1, y1], fill=c_pri)
        draw.rectangle([cx - 10, cy - 8, cx + 10, cy + h // 5], fill=c_sec)
        for bx in range(cx - 10, cx + 11, 5):
            draw.rectangle([bx, cy - 12, bx + 2, cy - 8], fill=c_sec)
        draw.ellipse([cx - 3, cy - 2, cx + 3, cy + 5], fill=c_bg)
    elif theme == "racer":
        draw.polygon([(x0 + 2, y1), (cx - 4, cy), (cx + 4, cy), (x1 - 2, y1)], fill=(55, 60, 72))
        draw.line([(cx, cy), (cx, y1)], fill=c_sec, width=1)
        draw.rectangle([cx - 8, cy + 3, cx + 8, cy + 10], fill=c_pri)
    elif theme == "mecha":
        draw.rectangle([cx - 9, cy - 10, cx + 9, cy + 9], fill=c_pri)
        draw.rectangle([cx - 6, cy - 7, cx + 6, cy - 3], fill=c_sec)
        draw.rectangle([cx - 13, cy - 5, cx - 9, cy + 5], fill=c_sec)
        draw.rectangle([cx + 9, cy - 5, cx + 13, cy + 5], fill=c_sec)
    else:  # island
        draw.rectangle([x0, cy + h // 5, x1, y1], fill=(38, 118, 205))
        draw.pieslice([cx - 14, cy - 2, cx + 14, cy + 16], 180, 360, fill=c_sec)
        draw.ellipse([x1 - 14, y0 + 4, x1 - 5, y0 + 13], fill=c_pri)


def render_box_art(console: str, slug: str, l1: str, l2: str, theme: str, pal: tuple) -> Image.Image:
    """Single standalone box inside an 80x80 transparent canvas (no stacked boxes)."""
    aw, ah, style = CONSOLES[console]
    bw, bh = fit_box(aw, ah, 80, 80)
    canvas = Image.new("RGBA", (80, 80), (0, 0, 0, 0))

    # Single flat box surface
    box = Image.new("RGBA", (bw, bh), (20, 20, 24, 255))
    d = ImageDraw.Draw(box)
    font = ImageFont.load_default()

    if style == "nes_blackbox":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(18, 18, 22))
        d.rectangle([3, 3, bw - 4, 13], fill=(220, 35, 35))
        draw_scene(d, 5, 16, bw - 6, bh - 16, theme, pal, hash(slug))
    elif style == "sms_grid":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(242, 244, 248))
        for gx in range(4, bw - 4, 6):
            d.line([(gx, 4), (gx, bh - 5)], fill=(210, 215, 225))
        for gy in range(4, bh - 4, 6):
            d.line([(4, gy), (bw - 5, gy)], fill=(210, 215, 225))
        d.rectangle([4, 4, bw - 5, 12], fill=(215, 35, 45))
        draw_scene(d, 6, 15, bw - 7, bh - 16, theme, pal, hash(slug))
    elif style == "gb_stripe":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(215, 215, 210))
        d.rectangle([0, 0, 11, bh - 1], fill=(55, 55, 65))
        d.line([(12, 0), (12, bh - 1)], fill=(155, 30, 85), width=2)
        draw_scene(d, 15, 5, bw - 5, bh - 16, theme, pal, hash(slug))
    elif style == "gbc_banner":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(245, 245, 245))
        d.rectangle([0, 0, 11, bh - 1], fill=(105, 55, 175))
        draw_scene(d, 14, 4, bw - 4, bh - 16, theme, pal, hash(slug))
    elif style == "gg_purple":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(52, 26, 98))
        d.rectangle([3, 3, bw - 4, 12], fill=(225, 45, 130))
        draw_scene(d, 5, 15, bw - 6, bh - 16, theme, pal, hash(slug))
    elif style == "ngpc_silver":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(210, 215, 225))
        d.rectangle([0, 0, bw - 1, 11], fill=(25, 75, 165))
        draw_scene(d, 5, 14, bw - 6, bh - 16, theme, pal, hash(slug))
    elif style == "tg16_orange":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(20, 20, 24))
        d.rectangle([0, 0, 9, bh - 1], fill=(240, 105, 20))
        draw_scene(d, 12, 5, bw - 5, bh - 16, theme, pal, hash(slug))
    else:  # gba_side
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(30, 35, 85))
        d.rectangle([0, 0, 12, bh - 1], fill=(95, 75, 185))
        draw_scene(d, 15, 4, bw - 4, bh - 16, theme, pal, hash(slug))

    # Crisp 1px box outline and bottom title strip
    d.rectangle([0, 0, bw - 1, bh - 1], outline=(10, 10, 12))
    d.rectangle([2, bh - 14, bw - 3, bh - 3], fill=(15, 15, 18))
    d.text((5, bh - 13), l1[:8], fill=(255, 255, 255), font=font)

    # Paste once centered inside 80x80 transparent canvas
    ox = (80 - bw) // 2
    oy = (80 - bh) // 2
    canvas.paste(box, (ox, oy))
    return canvas


def render_title_screen(console: str, slug: str, l1: str, l2: str, theme: str, pal: tuple) -> Image.Image:
    """120x80 sharp-cornered, full-bleed GBA title screen capture with NO hardware frame."""
    canvas = Image.new("RGBA", (120, 80), (0, 0, 0, 255))
    d = ImageDraw.Draw(canvas)
    c_bg, c_pri, c_sec = pal

    # Full-bleed sharp-cornered game backdrop
    draw_scene(d, 0, 0, 119, 79, theme, pal, hash(slug) + 99)

    # Subtle dark band behind title text for contrast while keeping sharp rectangular edges
    d.rectangle([0, 14, 119, 58], fill=(10, 12, 18, 190))

    # Pixel-scaled title text
    font = ImageFont.load_default()
    tmp = Image.new("RGBA", (60, 28), (0, 0, 0, 0))
    td = ImageDraw.Draw(tmp)
    td.text((3, 2), l1, fill=(0, 0, 0, 255), font=font)
    td.text((2, 1), l1, fill=c_sec + (255,), font=font)
    td.text((3, 14), l2, fill=(0, 0, 0, 255), font=font)
    td.text((2, 13), l2, fill=(255, 255, 255, 255), font=font)

    scaled = tmp.resize((112, 52), resample=Image.NEAREST)
    canvas.alpha_composite(scaled, (4, 12))

    # Sharp-cornered "PRESS START" prompt along bottom edge
    d.rectangle([0, 64, 119, 79], fill=(10, 12, 18, 220))
    prompt = "PRESS START"
    pw = len(prompt) * 6
    d.text(((120 - pw) // 2, 68), prompt, fill=(245, 245, 250), font=font)

    return canvas


def main() -> None:
    os.makedirs("out/boxart", exist_ok=True)
    os.makedirs("out/titles", exist_ok=True)

    for console, entries in GAMES.items():
        for slug, l1, l2, theme, pal in entries:
            box_img = render_box_art(console, slug, l1, l2, theme, pal)
            title_img = render_title_screen(console, slug, l1, l2, theme, pal)
            box_img.save(f"out/boxart/{console}_{slug}.png")
            title_img.save(f"out/titles/{console}_{slug}.png")

    print("Generated 24 standalone 80x80 boxart PNGs and 24 sharp 120x80 title screen PNGs in ./out/")


if __name__ == "__main__":
    main()
