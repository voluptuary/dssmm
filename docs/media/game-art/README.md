# Showcase sample artwork

Thirty-six fictional game Box/Title pairs cut from the four
owner-supplied sheet composites `game-sheet-1.jpeg` …
`game-sheet-4.jpeg` in this folder (nine pairs per sheet, portrait box front
beside landscape title screen, in sheet order):

| Sheet | Games (box trade dress) |
| --- | --- |
| 1 | Tiny Digger (GB), Dino Splash (GBC), Solar Knight (GBA), Cyber Fox (GG), Space Marauder (SMS), Cyber Shogun (TG-16), Punch Fest (NGPC), Dungeon Delver (NES), Meteor Patrol (A26) |
| 2 | Clockwork Beetle (GB), Pirate Cat (GBC), Aether Wing (GBA), Thunder Shark (GG), Jungle Quest (SMS), Star Striker (TG-16), Street Hoops (NGPC), Wizard's Tower (NES), Canyon Runner (A26) |
| 3 | Frost Rabbit (GB), Star Bug (GBC), Phantom Thief (GBA), Laser Tiger (GG), Deep Sea Diver (SMS), Metal Wing (TG-16), Mini Brawl (NGPC), Shadow Ninja (NES), Asteroid Shield (A26) |
| 4 | Sprout: Botany Lab (GB), Cyber Beat (GBC), Clockwork Tactics (GBA), Rad Surf (GG), Caveman Pinball (SMS), Haunted Manor (TG-16), Pocket Links (NGPC), Wasteland Racer (NES), Deep Sea Salvage (A26) |

## Formats

- `<slug>-box.png/.bmp` — 80×80 canvas, cover fitted preserving its
  aspect ratio. Transparency comes only from the letterbox padding
  (DSSMM DST1 method: disk pixels `0x0000`, `DST1` in the BMP reserved
  header bytes). Image content is never colour-keyed, so dark artwork
  stays fully opaque; opaque pure black is stored as `0x0001` so the
  loaders' zero-pixel tagging cannot mistake it for transparency.
- `<slug>-title.png/.bmp` — 240×160, fitted preserving aspect with
  opaque edge-colour padding, no transparency. BMPs are top-down
  BGR555 with no marker.

These are sample images, not released games or bundled emulator
content. Fixture builders that target the firmwares' native 120×80
title size downscale the 240×160 masters when staging.

## Regenerating

```sh
python3 docs/media/game-art/cut_sheet.py
```

`cut_sheet.py` segments each sheet by projection (the sheets have
black backgrounds; no flood-fill or content keying is used), fits
boxes/titles as above, and rewrites `manifest.json` with every pair's
source crop coordinates. Brand lettering visible on the sheets is
part of the owner-supplied composites and is retained as-is inside
the crops.

These pairs replace the earlier generated samples (image-gen pairs
and the single `media/art-sheet.png` cut set), which have been
removed.
