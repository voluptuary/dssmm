# Native menu showcase captures

The README GIFs show actual EZ-FLASH DE and SuperFW Chis renderers in stock
SDL mGBA 0.10.1. The preview fixtures supply fictional directory entries and
decoded artwork. The EZ-FLASH folder transition is a fixture navigation seam;
the SuperFW folder and SD games are separate native renderer scenes. The GIFs
contain no simulated web UI, interpolated frames or gradient placeholder art.
Thirty-six fictional cover/title pairs are in demo-art/, cut from
the four owner-supplied media/game-sheet-*.jpeg composites: Box art
is 80x80 with transparent (DST1) padding only around the
aspect-preserved cover, and Title art is 240x160 with opaque
edge-colour padding. Fixture builders downscale titles to the
firmwares' native 120x80 when staging. See demo-art/README.md for
the pair list and regeneration command. The transparent `R` folder sprite comes from the release folder-art
archive. These are illustrative assets, not actual games. Hardware
timing/storage behavior is not qualified.

The SuperFW menu GIF is a Chis management walk: populated Start tiles with
last-played title and box art, Info and Tools (System), ROM information with
load/launch actions, firmware update, NOR erase confirmation,
loading/patching options, SD loading and NOR writing progress, pending-save
("Saving previous game") screens with box and title art, Settings home with
Games and Hardware categories, Interface settings changes, and the
settings-saving notice. The carousel GIF is display-focused: horizontal and
vertical Recents in title and box art plus list and empty states, a mixed
SD artwork carousel in vertical, horizontal and list views (square
Game Boy/GBA/GBC covers and a taller transparent-margined NES cover),
per-system custom folder art in box and title forms from the release
folder-art archive, transparent `DST1` letter-folder art, Chis NOR
title/box carousels in both orientations. The current SuperFW carousel
GIF uses the Steel top-bar and accent as its main colourway, with a
Dark-theme clip and a blue-accent folder-title clip as variants. Transparent folder sprites
and cover margins blend with the background; captures use actual renderer
frames with no invented in-between frames. SuperFW uses multiple accent and
top-bar colors; light is used unless noted. Final GIFs are 480x320 pixels,
twice the native 240x160 frame size using nearest-neighbor scaling.

SuperFW capture notes (2026-12-05 recapture, Chis ELF): clips are built with
`superfw/scripts/build-native-settings-preview.py` scenes and recorded with
`scripts/record-menu-preview.py` (real D-pad input where the fixture
forwards it: Start/showcase and carousel scenes), then joined with
`scripts/assemble-menu-previews.py`; the sidecar JSON lists every source
clip. All clips use `--reference --clock-format 12`, giving a visible
`03:34 PM` top-bar clock and suppressing the fixture's green completion
marker in the top-right corner (non-reference captures show `--:--:--` and
the marker). Static popup scenes do not forward keys and are captured as
stills. Single-entry and list scenes can produce no visible change under the
recorder's input assertion and must be captured keyless. Help scenes 25/26 were removed from the harness: the firmware Help
category was replaced by Info in `f56880b`, leaving the scenes referencing
the deleted `launcher_help_topic` symbol. Progress callbacks render a static 50% bar at
the fixture's fixed `(1, 2)` progress point. SD/NOR list views in these
captures include the firmware fix that starts list rows at y=20 (7 visible
rows) below the 19px top bar, matching the Recents geometry, and framebuffer
selection bars in SD/NOR/Recents lists (the earlier OAM icon strip was
invisible in DSSMM Light).

The EZ-FLASH AIR GIF (media/dssmm-ezfair-menus.gif, provenance in its JSON
sidecar; both removed from the repo 2026-12-09 at owner request —
regenerate with the recorder below) was a single deterministic scene
walk recorded with
`ezfair/scripts/record-scene-walk.py`: the fixture ROM injects the key
sequence itself (scenario 20 in `ezfair/tests/air-sd-mgba.c`), so there are
no host-key races or interpolated frames. The Start screen shows a
DE-style last-played panel (scaled artwork + cleaned name) above compact
tiles. It visits every Start tile with
Light/Dark/Auto theme cycles, SD folders and Off/Title/Box/carousel views,
the SD and NOR file menus and the delete confirmation, the NOR list and
carousel, Recents, Favorites, Settings with all 16 Interface accents, the
nested View options (Thumbnails, Wrap list, Clean list, Animations), the
Games editor and read-only System page, and Help.
Carousel captions are centered under the artwork (the NOR caption no longer
sits on the art). It uses the reconstructed DSSMM
`image.bin` and the demo-art BMP showcase card built by
`ezfair/scripts/prepare-scene-card.py`. The recorder stability-samples
settled native frames, coalesces identical ticks, and drops single-tick and
A-B-A presentation tears. See the dated capture section in
`ezfair/HANDOFF.md` for the full method and failure log before recapturing.

All six showcase GIFs (EZ-FLASH, SuperFW Chis and EZ-FLASH AIR
carousels/menus) were recaptured 2026-12-09 with the game-sheet art
from demo-art/: top bars show the user name `User` and a 10:47 clock,
Start screens show a populated last-played game with matching artwork,
and theme/accent variation is shown across menu views rather than by
cycling one settings screen. The ezfair-menus GIF is the full
scenario-20 walk and ezfair-carousels is its carousel segment
(folder/game/NOR carousels before the Interface tour).

Clips were recorded in stock SDL mGBA 0.10.1 under a private Xvfb
display with real keyboard input: SuperFW via
`scripts/record-menu-preview.py`, EZ-FLASH via F12 framebuffer
screenshot sequences after each key settle (atomic frames; the X11
window grabber tears mid-redraw frames), AIR via
`ezfair/scripts/record-scene-walk.py`. Assembly coalesces identical
frames and caps holds (menus 900 ms, carousels 700 ms, clip edges
300 ms) with no invented frames, and drops empty carousel-clearing
frames. GIFs use 2x nearest-neighbor presentation and a shared
256-color palette; per-GIF sidecar JSON lists source clips with
SHA-256 records. No BIOS or executable fixture ROM is included in
the public documentation assets.

Uniformity pass (2026-12-10, round 2): the three carousel sets are
paced alike (EZ-FLASH 32.4 s/113 frames, SuperFW 34.3 s/325 frames
retimed 0.62x, AIR 24.2 s unchanged) with the same clip structure
(horizontal/vertical title and box scrolls over the full demo-art
set, custom console folder art in box and title forms, DST1 letter
folders, dark/theme variants; SuperFW adds SD horizontal box, list
title/box views and NOR title, and uses Steel top-bar/accent as its
main colourway). EZ-FLASH list-view clips are not included: the
preview fixture does not seed the list body, so those scenes render
the art column only; the SuperFW list clips show the name rows
without side artwork (no BMPs staged in the fixture SD image).
The three menu sets focus on Start, settings categories,
Interface/View options, Games/Hardware, game loading and management
screens, each now ending with a short horizontal/vertical carousel
excerpt (EZ-FLASH 24.9 s, SuperFW 16.0 s retimed 0.7x, AIR 26.1 s
retimed 0.85x from the trimmed scenario-20 walk). AIR console
folder art is not in the AIR carousels GIF: the scenario-20 walk
does not visit the console-folder view. Frames were re-assembled
streaming with `scripts/assemble-showcase-gifs.py`
(coalesced/capped/retimed; no invented frames) after the previous
801-frame/127 s SuperFW carousel assembly overflowed the workspace;
sidecar JSON durations/frames/unique counts and
`capture-provenance.json` hashes match the shipped files. Shared
palettes are sampled across each whole GIF (never from a single
frame) so colours survive retiming/reassembly.

From repository root with the usual devkitARM environment:

```sh
python3 ezfomegade/scripts/build-native-menu-preview.py --scene 7 --art-dir docs/media/demo-art --art-style title
python3 scripts/record-menu-preview.py --rom ezfomegade/build/native-preview.gba --out /tmp/ezflash-title.gif --keys Right,Right,Right,Right,Left
# Repeat with scene 8, --art-style box and Down,Down,Down,Down,Up.
# For the folder clip, use scene 9, --art-style box, --folder-art-archive
# /path/to/folder-art.zip, and the keyboard sequence x,Right,z (GBA A/Right/B).
make superfw BOARD=chis
python3 superfw/scripts/build-native-settings-preview.py --scene 23 --font 1 --reference --topbar 6 --folder-art-archive /path/to/folder-art.zip --out superfw/build/readme-sd-folder
# Capture scene 23 as a still with --frames 1 --keys ''.
# Scene 24 with --showcase --art-dir docs/media/demo-art shows mixed square
# Game Boy/GBA/GBC-style covers and a taller NES cover in the synthetic SD renderer.
# Scenes 16 and 19 show the Chis NOR Title and Box carousels.
# Multiple accent/top-bar colors: add --accent 0..6 and --topbar 0..6;
# --view 0|1|2 selects list, horizontal, vertical. Scene 10 uses --recent-title
# and --recent-art title|box with --art-dir for last-played Start artwork.
# Per-system custom folder art in scene 24:
# python3 superfw/scripts/build-native-settings-preview.py --scene 24 \
#   --sd-folders --folder-art-mode box --folder-art-archive /path/to/folder-art.zip \
#   --view 1 --showcase ...
python3 scripts/assemble-menu-previews.py --out /tmp/carousels.gif /tmp/folder.gif /tmp/sd-box.gif /tmp/nor-title.gif /tmp/nor-box.gif
# The shipped SuperFW GIFs are assembled the same way from recorder clips;
# docs/media/superfw-*.json lists every source clip for the exact order.
# EZ-FLASH AIR scene walk (see ezfair/HANDOFF.md for the full method):
make -C ezfair image-theme
python3 ezfair/scripts/build-air-mgba.py --box --favorites --assets ezfair/build-image/image-themed.bin --scenario 20
python3 ezfair/scripts/prepare-scene-card.py --out /tmp/scene-card.img
python3 ezfair/scripts/build-air-mgba.py --assets ezfair/build-image/image-themed.bin --sd-image /tmp/scene-card.img --scenario 20
python3 ezfair/scripts/record-scene-walk.py --rom ezfair/build-mgba/air-sd-fixture.gba --out /tmp/scene.gif
```

Static menu montages use short native-capture holds. DE includes Start and
grouped settings. Generated binaries/screenshots remain in ignored project
build dirs; only the final GIFs, sample PNGs, prompts and provenance are
tracked here.
