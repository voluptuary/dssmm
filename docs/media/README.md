# Native menu showcase captures

The README GIFs show actual EZ-FLASH DE and SuperFW Chis renderers in stock
SDL mGBA0.10.1. They are not simulated web UIs or interpolated animation.
Original fictional cover/title samples are in demo-art/; image-generation
prompts and image fingerprints are retained there. The NES sample uses a tall
retail-style cover and the Game Boy sample uses a square cover with the silver
system stripe. Their 120x80 Title images are separate landscape game title
screens, while the 80x80 Box images preserve transparent margins around the
covers. These are illustrative assets, not actual games. Hardware
timing/storage behavior is not qualified.

The universal record-menu-preview.py and assemble-menu-previews.py tools use
Pillow, a private Xvfb display/config and real D-pad input. Capture metadata
records native ROM/image fingerprints and timing. GIFs use 2x nearest-neighbor
presentation and a shared 256-color palette. No BIOS or executable fixture ROM
is included in the public documentation assets.

From repository root with the usual devkitARM environment:

```sh
python3 ezfomegade/scripts/build-native-menu-preview.py --scene 7 --art-dir docs/media/demo-art --art-style title
python3 scripts/record-menu-preview.py --rom ezfomegade/build/native-preview.gba --out /tmp/ezflash-horizontal.gif --keys Right,Right,Left
# Repeat with scene 8 and --art-style box for the vertical clip.
make superfw BOARD=chis
python3 superfw/scripts/build-native-settings-preview.py --scene 16 --font 1 --reference --showcase --topbar 6 --art-dir docs/media/demo-art --out superfw/build/readme-horizontal
python3 scripts/record-menu-preview.py --rom superfw/build/readme-horizontal/native-settings.gba --out /tmp/superfw-horizontal.gif --keys Right,Right,Left
# Repeat with scene 19 and Down,Down,Up for the vertical Box clip.
python3 scripts/assemble-menu-previews.py --out /tmp/carousels.gif /tmp/horizontal.gif /tmp/vertical.gif
```

Static menu montages use native scene captures with 1.4s holds. SuperFW includes
Start, Interface, Loading and Patching options; DE includes Start and grouped
settings. Generated binaries/screenshots remain in ignored project build dirs;
only the final GIFs, sample PNGs, prompts and provenance are tracked here.
