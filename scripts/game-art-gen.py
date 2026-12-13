import os
import random
import zlib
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
    "atari2600": (1.0, 1.25, "atari2600_brown"),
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
    "atari2600": [
        ("star_shield", "STAR", "SHIELD", "space", ((35, 25, 60), (240, 140, 30), (90, 200, 240))),
        ("desert_tank", "DESERT", "TANK", "mecha", ((190, 130, 60), (120, 70, 30), (240, 220, 170))),
        ("jungle_patrol", "JUNGLE", "PATROL", "island", ((30, 80, 45), (240, 170, 40), (240, 240, 200))),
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
        for _ in range(42):
            sx = rng.randint(x0 + 1, max(x0 + 1, x1 - 2))
            sy = rng.randint(y0 + 1, max(y0 + 1, y1 - 2))
            draw.point((sx, sy), fill=(255, 255, 255))
            if rng.random() < 0.3:
                draw.point((min(sx + 1, x1), sy), fill=(255, 255, 255))
        pr = max(4, min(w, h) // 6)
        px, py = x0 + pr + 3, y1 - pr - 3
        draw.ellipse([px - pr, py - pr, px + pr, py + pr], fill=c_pri)
        draw.ellipse([px - pr - 3, py - 2, px + pr + 3, py + 2], outline=c_sec)
        nose_y = y0 + max(3, h // 8)
        base_y = min(y1 - 6, cy + h // 4)
        draw.polygon(
            [(cx + w // 6, nose_y), (cx + w // 6 - 6, base_y), (cx + w // 6 + 6, base_y)],
            fill=c_sec,
        )
        draw.ellipse([cx + w // 6 - 2, nose_y + 4, cx + w // 6 + 2, nose_y + 8], fill=(255, 255, 255))
        draw.polygon(
            [(cx + w // 6 - 3, base_y), (cx + w // 6 + 3, base_y), (cx + w // 6, base_y + 5)],
            fill=c_pri,
        )
        draw.rectangle([x0, y1 - 3, x1, y1], fill=c_sec)
    elif theme == "castle":
        ground_y = cy + h // 5
        draw.rectangle([x0, ground_y, x1, y1], fill=c_pri)
        wall_x0, wall_x1 = cx - w // 3, cx + w // 3
        draw.rectangle([wall_x0, cy - 2, wall_x1, ground_y], fill=c_sec)
        for bx in range(wall_x0, wall_x1 - 2, 5):
            draw.rectangle([bx, cy - 6, bx + 2, cy - 2], fill=c_sec)
        for tx in (wall_x0 - 4, wall_x1 - 6):
            draw.rectangle([tx, cy - h // 4, tx + 10, ground_y], fill=c_sec)
            for bx in range(tx, tx + 9, 4):
                draw.rectangle([bx, cy - h // 4 - 4, bx + 2, cy - h // 4], fill=c_sec)
            pole_x = tx + 5
            draw.line([(pole_x, cy - h // 4 - 4), (pole_x, cy - h // 4 - 10)], fill=(255, 255, 255))
            draw.polygon(
                [(pole_x, cy - h // 4 - 10), (pole_x + 6, cy - h // 4 - 8), (pole_x, cy - h // 4 - 6)],
                fill=c_pri,
            )
        draw.rectangle([cx - 4, ground_y - 9, cx + 4, ground_y], fill=c_bg)
        draw.ellipse([cx - 4, ground_y - 12, cx + 4, ground_y - 6], fill=c_bg)
        mr = max(3, min(w, h) // 9)
        draw.ellipse([x1 - mr - 4, y0 + 3, x1 - 4, y0 + 3 + mr * 2], fill=c_sec)
    elif theme == "racer":
        horizon_y = cy - h // 6
        draw.rectangle([x0, horizon_y, x1, y1], fill=c_pri)
        draw.polygon([(x0 + 2, y1), (cx - 4, horizon_y), (cx + 4, horizon_y), (x1 - 2, y1)], fill=(55, 60, 72))
        for step in range(4):
            seg_y = horizon_y + step * max(2, (y1 - horizon_y) // 6)
            seg_w = 1 + step
            draw.rectangle([cx - seg_w // 2, seg_y, cx + seg_w // 2, seg_y + 2], fill=c_sec)
        car_w, car_h = max(16, w // 3), max(7, h // 6)
        car_x, car_y = cx - car_w // 2, y1 - car_h - 4
        draw.rectangle([car_x, car_y, car_x + car_w, car_y + car_h], fill=c_pri)
        draw.rectangle([car_x + car_w // 4, car_y - 4, car_x + car_w * 3 // 4, car_y], fill=c_sec)
        draw.rectangle([car_x + 2, car_y + car_h - 3, car_x + 7, car_y + car_h], fill=(15, 15, 18))
        draw.rectangle([car_x + car_w - 7, car_y + car_h - 3, car_x + car_w - 2, car_y + car_h], fill=(15, 15, 18))
        draw.line([(car_x - 2, car_y - 2), (car_x - 2, car_y - 6), (car_x + car_w + 2, car_y - 6), (car_x + car_w + 2, car_y - 2)], fill=c_sec)
    elif theme == "mecha":
        torso_w = max(16, w // 3)
        torso_h = max(14, h // 3)
        draw.ellipse([cx - torso_w, y1 - 5, cx + torso_w, y1 - 1], fill=(12, 12, 16))
        draw.rectangle([cx - torso_w // 3, cy + torso_h // 2, cx - 3, y1 - 3], fill=c_pri)
        draw.rectangle([cx + 3, cy + torso_h // 2, cx + torso_w // 3, y1 - 3], fill=c_pri)
        draw.rectangle([cx - torso_w // 2, cy - torso_h // 2, cx + torso_w // 2, cy + torso_h // 2], fill=c_pri)
        draw.ellipse([cx - 4, cy - 3, cx + 4, cy + 4], fill=c_sec)
        draw.rectangle([cx - torso_w // 2 - 7, cy - torso_h // 3, cx - torso_w // 2 - 1, cy + torso_h // 3], fill=c_sec)
        draw.rectangle([cx + torso_w // 2 + 1, cy - torso_h // 3, cx + torso_w // 2 + 7, cy + torso_h // 3], fill=c_sec)
        head_w = max(10, torso_w // 2)
        head_y = cy - torso_h // 2 - max(8, h // 5)
        draw.rectangle([cx - head_w // 2, head_y, cx + head_w // 2, head_y + max(7, h // 6)], fill=c_sec)
        draw.rectangle([cx - head_w // 2 + 2, head_y + 3, cx + head_w // 2 - 2, head_y + 5], fill=c_bg)
        draw.line([(cx, head_y), (cx, max(y0 + 2, head_y - 5))], fill=c_sec)
        draw.point((cx, max(y0 + 2, head_y - 5)), fill=c_pri)
    else:  # island
        draw.rectangle([x0, cy + h // 5, x1, y1], fill=(38, 118, 205))
        sun_r = max(4, min(w, h) // 7)
        draw.ellipse([x1 - sun_r - 3, y0 + 3, x1 - 3, y0 + 3 + sun_r * 2], fill=c_pri)
        for wy in range(cy + h // 5 + 3, y1 - 2, 5):
            for _ in range(3):
                wx = rng.randint(x0 + 2, max(x0 + 2, x1 - 8))
                draw.line([(wx, wy), (wx + 5, wy)], fill=(255, 255, 255))
        isl_w = max(18, w // 2)
        draw.pieslice([cx - isl_w // 2, cy - 2, cx + isl_w // 2, cy - 2 + max(8, h // 3)], 180, 360, fill=c_sec)
        trunk_base_y = cy + max(2, h // 8)
        trunk_top_x = cx + isl_w // 6
        trunk_top_y = cy - max(8, h // 3)
        draw.line([(cx, trunk_base_y), (trunk_top_x, trunk_top_y)], fill=(120, 80, 40), width=2)
        for dx, dy in ((-9, -3), (-6, -7), (0, -9), (6, -7), (9, -3)):
            draw.line([(trunk_top_x, trunk_top_y), (trunk_top_x + dx, trunk_top_y + dy)], fill=(40, 160, 80))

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
        draw_scene(d, 5, 16, bw - 6, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "sms_grid":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(242, 244, 248))
        for gx in range(4, bw - 4, 6):
            d.line([(gx, 4), (gx, bh - 5)], fill=(210, 215, 225))
        for gy in range(4, bh - 4, 6):
            d.line([(4, gy), (bw - 5, gy)], fill=(210, 215, 225))
        d.rectangle([4, 4, bw - 5, 12], fill=(215, 35, 45))
        draw_scene(d, 6, 15, bw - 7, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "gb_stripe":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(215, 215, 210))
        d.rectangle([0, 0, 11, bh - 1], fill=(55, 55, 65))
        d.line([(12, 0), (12, bh - 1)], fill=(155, 30, 85), width=2)
        draw_scene(d, 15, 5, bw - 5, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "gbc_banner":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(245, 245, 245))
        d.rectangle([0, 0, 11, bh - 1], fill=(105, 55, 175))
        draw_scene(d, 14, 4, bw - 4, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "gg_purple":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(52, 26, 98))
        d.rectangle([3, 3, bw - 4, 12], fill=(225, 45, 130))
        draw_scene(d, 5, 15, bw - 6, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "ngpc_silver":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(210, 215, 225))
        d.rectangle([0, 0, bw - 1, 11], fill=(25, 75, 165))
        draw_scene(d, 5, 14, bw - 6, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "tg16_orange":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(20, 20, 24))
        d.rectangle([0, 0, 9, bh - 1], fill=(240, 105, 20))
        draw_scene(d, 12, 5, bw - 5, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    elif style == "atari2600_brown":
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(168, 84, 32))
        d.rectangle([3, 3, bw - 4, 10], fill=(20, 20, 24))
        draw_scene(d, 5, 14, bw - 6, bh - 16, theme, pal, zlib.crc32(slug.encode()))
    else:  # gba_side
        d.rectangle([0, 0, bw - 1, bh - 1], fill=(30, 35, 85))
        d.rectangle([0, 0, 12, bh - 1], fill=(95, 75, 185))
        draw_scene(d, 15, 4, bw - 4, bh - 16, theme, pal, zlib.crc32(slug.encode()))

    # Crisp 1px box outline and bottom title strip
    d.rectangle([0, 0, bw - 1, bh - 1], outline=(10, 10, 12))
    strip_color = tuple(int(c * 0.55) for c in pal[1])
    d.rectangle([2, bh - 23, bw - 3, bh - 3], fill=strip_color)
    title_font = font
    for size in (10, 9, 8, 7, 6):
        try:
            candidate = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", size)
        except OSError:
            break
        title_font = candidate
        if candidate.getlength(l1) <= bw - 14 and candidate.getlength(l2) <= bw - 14:
            break
    line_h = 11 if title_font == font else title_font.size + 1
    y = bh - 23 + max(0, (21 - line_h * 2) // 2)
    for line in (l1, l2):
        tw = title_font.getlength(line)
        d.text(((bw - tw) / 2, y), line, fill=(255, 255, 255), font=title_font)
        y += line_h

    # Paste once centered inside 80x80 transparent canvas
    ox = (80 - bw) // 2
    oy = (80 - bh) // 2
    canvas.paste(box, (ox, oy))
    return canvas


def render_title_screen(console: str, slug: str, l1: str, l2: str, theme: str, pal: tuple) -> Image.Image:
    """120x80 sharp-cornered, full-bleed title screen with fitted pixel text."""
    canvas = Image.new("RGBA", (120, 80), (0, 0, 0, 255))
    d = ImageDraw.Draw(canvas)
    _c_bg, c_pri, c_sec = pal

    draw_scene(d, 0, 0, 119, 79, theme, pal, zlib.crc32(slug.encode()) + 99)

    # Title text fitted to the canvas width (shrinks until both lines fit).
    font = ImageFont.load_default()
    for size in (18, 16, 14, 12, 11, 10):
        try:
            candidate = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", size)
        except OSError:
            break
        font = candidate
        if candidate.getlength(l1) <= 112 and candidate.getlength(l2) <= 112:
            break
    line_h = font.size + 2 if hasattr(font, "size") else 14
    y = 10
    for line, color in ((l1, c_sec), (l2, (255, 255, 255))):
        tw = font.getlength(line)
        tx = (120 - tw) / 2
        d.text((tx + 1, y + 1), line, fill=c_pri, font=font)
        d.text((tx, y), line, fill=color, font=font)
        y += line_h

    # Sharp-cornered "PRESS START" prompt along the bottom edge.
    prompt = "PRESS START"
    prompt_font = ImageFont.load_default()
    d.rectangle([0, 64, 119, 79], fill=tuple(int(c * 0.65) for c in c_pri) + (235,))
    pw = prompt_font.getlength(prompt)
    d.text(((120 - pw) / 2, 68), prompt, fill=(245, 245, 250), font=prompt_font)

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

    count = sum(len(entries) for entries in GAMES.values())
    print(f"Generated {count} standalone 80x80 boxart PNGs and {count} sharp 120x80 title screen PNGs in ./out/")


if __name__ == "__main__":
    main()
