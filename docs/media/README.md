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

The SuperFW menu GIF shows a populated Start tile, settings, ROM information,
Loading and Patching options, and the pending-save screen. The carousel GIF
shows folder art, a mixed SD Box carousel with
square Game Boy/GBA/GBC covers and a taller NES cover, plus horizontal and
vertical Chis NOR carousels. SuperFW captures consistently use the Steel
accent and top-bar colors. Final GIFs are 480x320 pixels, twice the native
240x160 frame size using nearest-neighbor scaling.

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
python3 scripts/assemble-menu-previews.py --out /tmp/carousels.gif /tmp/folder.gif /tmp/sd-box.gif /tmp/nor-title.gif /tmp/nor-box.gif
```

Static menu montages use native scene captures with 1.4s holds. DE includes
Start and grouped settings. Generated binaries/screenshots remain in ignored
project build dirs; only the final GIFs, sample PNGs, prompts and provenance are
tracked here. SuperFW GIF copies and the user-facing change list are also in the
repository-root `media/` folder.
