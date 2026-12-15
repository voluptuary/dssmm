# Native menu showcase captures

The README GIFs show actual EZ-FLASH DE and SuperFW Chis renderers in stock
SDL mGBA 0.10.1. The preview fixtures supply fictional directory entries and
decoded artwork. The EZ-FLASH folder transition is a fixture navigation seam;
the SuperFW folder and SD games are separate native renderer scenes. The GIFs
contain no simulated web UI, interpolated frames or gradient placeholder art.
Thirty-six fictional cover/title pairs are in game-art/, cut from
the four owner-supplied game-art/game-sheet-*.jpeg composites: Box art
is 80x80 with transparent (DST1) padding only around the
aspect-preserved cover, and Title art is 240x160 with opaque
edge-colour padding. Fixture builders downscale titles to the
firmwares' native 120x80 when staging. See game-art/README.md for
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
title/box carousels in both orientations, and seven-stop top-bar-color and
accent-color montages on the reference header. Transparent folder sprites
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

The EZ-FLASH DE menus GIF (`media/ezflash-menus.gif`, provenance in its
JSON sidecar) was replaced 2026-12-13 with a single continuous loop.
**Final working method — follow this for future recaptures; do not use
the earlier live-capture scripts** (`record-menu-live.py`,
`build-native-menu-live.py`, `native-menu-live.c`: patched kernel copy +
virtual-SD enumeration + wall-clock window grabs + heuristic frame
deletion produced torn redraw heads, deleted motion steps and static
holds):

- Fixture/build: `ezfomegade/tests/native-menu-walkthrough.c` +
  `ezfomegade/scripts/build-native-menu-walkthrough.py` (no kernel source
  changes). Production `Launcher_StartWindow` /
  `Launcher_SettingsWindow` / `Launcher_SettingsCategoryWindow` drive the
  flow; SD/Videos browsing uses production `Launcher_ShiftThumbCache` +
  `Draw_ModernLauncher_SD` (whose `Launcher_AnimateCarouselMove` presents
  the motion steps and `Launcher_DrawMotionRest` the rest frame — never
  full-redraw the carousel after a move, that is what creates blank
  redraw-head frames). Seams, all from the established preview fixture
  family: file/folder records pre-written as 120-byte `FM_FILE_FS` packs
  at the PSRAM tail window `0x08FF0000` (mGBA ROM there is read-only, so
  record stores do not persist — the pack *is* the record list; leave
  altname empty so identity == filename), a BMP `f_open` seam serving
  Title (120x80, `/SYSTEM/IMGS/`) and Box (80x80, `/SYSTEM/IMGS2/`) game
  art, custom folder art and movie stems (the seam marks served BMPs
  DST1, so the builder stores intended transparency as 0x0000 — tagged
  to the transparent sentinel by the loader — and opaque black as
  0x0001; serving raw 0x0000 blacks under a DST1 marker punches
  transparent holes in black text, e.g. the Game Gear wordmark.
  Direct `ScaleThumbToBox` seeding paths that bypass the loader
  (list-art slot, Start thumb) must instead use the builder's
  `*_sentinel` array variants — transparency as 0x8000, black as 0 —
  or transparent padding scales as a black canvas (Space Marauder
  list-art preview). Never convert via a RAM scratch copy of the
  artwork: EWRAM is full and a 19.2 KiB scratch buffer crashed title
  mode at boot), a
  `/SYSTEM/IMGS2/CUSTOM`
  directory listing for the custom-thumb manifest, root and `/Videos`
  listings for production path resolution, Start preview seeded from the
  Tiny Digger Title art (56x37 at native aspect), fixed RTC 10:47:23,
  user `User`, language index 1 (English (US)), theme index 0 —
  **Pale Blue accent throughout; do not cycle the Color setting**, or the
  spliced M/R sessions (which reboot at the default accent) visibly jump
  accent at the Videos segment.
- Recorder: `ezfomegade/scripts/record-menu-walkthrough.py`. Real
  xdotool key pulses (70 ms) into stock SDL mGBA 0.10.1 under Xvfb;
  tight native-1x window grabs keeping only distinct presented frames
  with timestamps; single redraw-head frames dropped in assembly (ink a
  strict subset of the next distinct frame and <300 ms — motion steps
  move art outside the next ink and are kept); holds are the measured
  durations capped at 1000 ms; **per-frame adaptive 256-colour
  palettes** (one shared palette sampled across the walk shifts movie
  poster reds/blacks green — measured against unquantized F12
  references); 2x nearest-neighbour, full frames, loop on. Rebuild with
  `record-menu-walkthrough.py --build` (builds all three ROMs) or the
  builder's `--records games|movies --mode G|M|R`.
- Scene progression (three sessions, hard-cut splices at the Videos
  entry/exit — the read-only record window holds one record set per ROM,
  games or movies, never both):
  1. **G** (games pack, full flow): Start (Tiny Digger) -> Down, Down
     (Settings tile) -> A categories -> Down x4 (Games/Hardware/Open
     SYSTEM/Help) -> Up x3 (Games) -> A Games submenu -> Down (Auto
     save) -> Right (toggle On) -> Down x2 -> B -> Up (Interface) -> A
     Interface -> Down (Clock format) -> Right (24h -> 12h) -> Down x4
     (Language English (US), Sounds, Theme, Color Pale Blue) -> Down x3
     (Load style, View mode Horizontal, View options) -> Down x4 (Wrap
     list, Start screen, Boot to, Featured) -> Up x4 (View options) ->
     A View options -> Down x3 (Thumbnails) -> Right (Title -> Box) ->
     Down (Art position) -> Right (Center -> Bottom) -> Down x4
     (Animations On, Side size Small) -> B, B, B (back to Start) -> Up
     (SD Card) -> A SD root -> Right x4 (NES, PC Engine, Game Gear,
     Videos; custom folder art, Videos = the `V` thumb) -> trim at the
     A press (discard this session's movie frames).
  2. **M** (movies pack, boots straight into Videos with Box/Bottom
     preset): 300 -> Right x4 (Blade Runner, Death to Smoochy, Fear and
     Loathing in Las Vegas, Fight Club) -> Left (Fear and Loathing);
     end on the hold (no B — the fixture loops back to movie 0).
  3. **R** (games pack, boots at the SD root on Videos, Box/Bottom
     preset): hold -> B -> Start screen (selection reset to the opening
     frame so the loop closes seamlessly).
- View-to-draw-function mapping (fixture tour modes): Horizontal =
  `Draw_ModernLauncher_SD`, Vertical =
  `Draw_ModernLauncher_SD_Vertical_State`, List =
  `Launcher_DrawListBodyFromCache(...,0)`, List-art =
  `Launcher_DrawListBodyFromCache(...,1)` with the seeded scaled slot —
  the same split the production main loop uses. **Pitfall:** `Draw_ModernLauncher_SD`
  is the horizontal draw only; calling it with `LAUNCHER_VIEW_LIST`
  active floats the filename at horizontal caption coordinates with no
  art panel (the S-mode bug found 2026-12-13 — a fixture bug, *not*
  reproducible on hardware, where View mode = List draws text rows).
  The L (list-art) session was verified unaffected: it uses the
  production list-art path and its preview lands at
  `Launcher_GetListArtRect` (Box: x=172, y=92, 60x60).
- Verify before shipping: contact-sheet every segment and cross-check
  sidecar input labels against the frames actually shown (a dropped
  Games block once sent Interface keys into the Sleep hotkey popup);
  inspect both splice points frame-by-frame; compare a poster frame's
  mean colour against an unquantized F12 reference of the same frame;
  confirm the topbar accent pixel is identical in all three sessions;
  scan for blank-caption frames; confirm the sidecar SHA-256 matches the
  shipped GIF. Emulator/visual evidence only — not hardware
  qualification. The head-drop pass is iterated until stable (caption
  redraws can span several presented frames), with an ink-collapse
  condition alongside the subset test. Movie entries use the kernel's
  `.agv` extension (GBAvid); an earlier fixture typo wrote `.agy`.

The EZ-FLASH carousels GIF (`media/ezflash-carousels.gif`, provenance in
its JSON sidecar) was rebuilt 2026-12-13 with the same framework
(`record-menu-walkthrough.py --carousels`): seven boot-mode sessions of
the walkthrough fixture spliced in order — **H** horizontal Box carousel
over the demo games (small sides, bottom aligned) -> **T** horizontal
Title carousel (equal sides) -> **V** vertical Box carousel -> **F**
custom-folder carousel (folder-art.zip console art; Videos = `V` thumb,
Music = `M` letter thumb) -> **M** Videos movie-art carousel (`.agv`)
-> **L** list-art view -> **S** list view. Same capture/assembly rules
as the menus walk above (distinct presented frames, iterated redraw-head
drop, measured holds capped at 1000 ms, per-frame palettes, Pale Blue
throughout, production `Launcher_AnimateCarouselMove` for
horizontal/vertical motion).

All six showcase GIFs (EZ-FLASH, SuperFW Chis and EZ-FLASH AIR
carousels/menus) were recaptured 2026-12-09 with the game-sheet art
from game-art/: top bars show the user name `User` and a 10:47 clock,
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
`ezfair/scripts/record-scene-walk.py`. The ezflash-menus walkthrough
and ezflash-carousels tour above instead tight-grab distinct presented
frames per session (its
fixture drives the production windows and motion path, so window grabs
land on presented animation steps; single redraw-head frames are dropped
in assembly). Assembly coalesces identical
frames and caps holds (menus 900 ms, carousels 700 ms, clip edges
300 ms) with no invented frames, and drops empty carousel-clearing
frames. GIFs use 2x nearest-neighbor presentation and (except
ezflash-menus, which uses per-frame palettes — see above) a shared
256-color palette; per-GIF sidecar JSON lists source clips with
SHA-256 records. No BIOS or executable fixture ROM is included in
the public documentation assets.

Uniformity pass (2026-12-10): the three carousel sets are paced
alike (EZ-FLASH 32.4 s, SuperFW 32.5 s sampled/coalesced from the
recorder clips to ~250 ms frames, AIR 24.2 s retimed) with identical
clip structure (horizontal/vertical title and box scrolls over the
full demo-art set, custom console folder art, DST1 letter folders,
dark/theme variants; SuperFW adds NOR). The three menu sets focus on
Start, settings categories, Interface/View options, Games/Hardware,
game loading and management screens (EZ-FLASH 19.4 s, SuperFW
20.8 s, AIR 25.3 s trimmed from the full walk to the settings tour,
date/time editor, View options and Help). Frames were re-assembled
streaming (sampled/coalesced/retimed; no invented frames) after the
previous 801-frame/127 s SuperFW carousel assembly overflowed the
workspace; sidecar JSON durations/frames/unique counts and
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
