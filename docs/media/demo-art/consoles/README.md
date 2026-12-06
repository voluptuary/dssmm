# Console showcase art set

Fictional retail-style game artwork for menu showcase captures on every
lane: 27 invented games (3 per system) with matching Box and Title art.

Systems: NES, Game Gear (gg), Master System (sms), Game Boy (gb),
Game Boy Color (gbc), Neo Geo Pocket Color (ngpc), TurboGrafx-16 (tg16),
Atari 2600 (atari2600), and Game Boy Advance (gba).

Layout per game (`manifest.json` indexes every entry):

- `<system>/<slug>-box.png` / `.bmp` — 80×80 box front. Retail aspect
  ratios are preserved inside the square canvas (taller boxes such as
  NES/TG16/GG are centered with transparent margins, never stretched);
  frames are generic trade-dress colors/bands per system, with no logos
  or trademarks. The transparent margins exercise DSSMM DST1 support.
- `<system>/<slug>-title.png` / `.bmp` — matching 120×80 full-bleed title
  screen in the same palette/theme, with the game title and a
  PRESS START prompt.

BMPs are DSSMM demo-art format: 54-byte header, top-down BGR555 rows,
`DST1` transparency marker whenever any pixel is transparent (Box art),
opaque marker otherwise (Title art). PNGs keep alpha for editing. Title
strips, title-screen shadows and PRESS START bands use each game's own
darkened palette primary color behind the text instead of black, so the
text stays high-contrast without a one-size-fits-all backdrop.

## Regenerating

Artwork is drawn procedurally (deterministic seeds) by
`scripts/game-art-gen.py` at the repository root:

```sh
mkdir -p /tmp/gameart && cd /tmp/gameart
python3 <repo>/scripts/game-art-gen.py
python3 <repo>/docs/media/demo-art/consoles/build_resources.py out
```

Re-running produces byte-identical PNGs. Titles, palettes, themes and
console aspects are table-driven in the generator; add games there and
rerun both steps.

## Using in a fixture card

Copy BMPs into the mirrored artwork trees a lane already uses, e.g. for a
ROM at `/ROMS/EXAMPLE.GBA` on the EZ-FLASH lanes:

- Title: `SYSTEM/IMGS/ROMS/EXAMPLE.bmp` (120×80)
- Box: `SYSTEM/IMGS2/ROMS/EXAMPLE.bmp` (80×80)

Game-code fallback paths (`SYSTEM/IMGS/A/R/<CODE>.bmp`) work the same way.
All titles are fictional; these are illustrative assets, not real games.
