# Native menu showcase captures

The README GIFs show actual EZ-FLASH DE and SuperFW Chis renderers in stock
SDL mGBA 0.10.1. The preview fixtures supply fictional directory entries and
decoded artwork. The EZ-FLASH folder transition is a fixture navigation seam;
the SuperFW folder and SD games are separate native renderer scenes. The GIFs
contain no simulated web UI, interpolated frames or gradient placeholder art.
Original fictional cover/title samples are in demo-art/; image-generation
prompts and image fingerprints are retained there. The NES sample uses a tall
retail-style cover and the Game Boy sample uses a square cover with the silver
system stripe. Their 120x80 Title images are separate landscape game title
screens, while the 80x80 Box images preserve transparent margins around the
covers. The transparent `R` folder sprite comes from the release folder-art
archive. These are illustrative assets, not actual games. Hardware
timing/storage behavior is not qualified.

The SuperFW menu GIF shows a populated Start tile with last-played game art
(title and box), ROM information, Tools, game/loading/patching options, erase
confirmation, Recents and SD/NOR carousels, pending-save with game art, a
seven-stop accent-color montage, and a seven-stop top-bar-color montage.
The carousel GIF shows smooth horizontal/vertical Recents with title and box
art, selection motion, a mixed SD artwork carousel (square Game Boy/GBA/GBC
covers and a taller NES cover), per-system custom folder art from the release
folder-art archive, transparent `DST1` letter art, and Chis NOR Title/Box
carousels. Transparent folder sprites and cover margins blend with the
background; captures use actual renderer frames with no invented in-between
frames. SuperFW uses multiple accent and top-bar colors; light is used unless
noted. Final GIFs are 480x320 pixels, twice the native 240x160 frame size
using nearest-neighbor scaling.

The universal record-menu-preview.py and assemble-menu-previews.py tools use
Pillow, a private Xvfb display/config and real keyboard input. Capture metadata
records native ROM/image fingerprints and timing. GIFs use 2x nearest-neighbor
presentation and a shared 256-color palette. No BIOS or executable fixture ROM
is included in the public documentation assets.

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
```

Static menu montages use short native-capture holds. DE includes Start and
grouped settings. Generated binaries/screenshots remain in ignored project
build dirs; only the final GIFs, sample PNGs, prompts and provenance are
tracked here.
