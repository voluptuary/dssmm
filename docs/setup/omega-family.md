# First-time setup: EZ-FLASH OMEGA family

The three OMEGA-family cartridges use different kernels. Identify the exact
model before downloading anything; never use one model's kernel or SYSTEM files
on another.

| Cartridge | Current download | Update file | Status |
| --- | --- | --- | --- |
| OMEGA Definitive Edition Rev. A/B | [8.4.3 DE](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3) | `ezkernelnew.bin` | Stable |
| Original OMEGA | [8.4.3 OMEGA](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-omega) | `ezkernel.bin` | Experimental; not hardware-tested |
| Newer OMEGA Definitive Edition B / BLUE | [8.4.3 BLUE](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-blue) | `ezbluekernel.bin` | Experimental; not hardware-tested |

The older Definitive Edition Rev. B is not the newer Definitive Edition B /
BLUE.

## Install the matching kernel

1. Back up the SD card, saves and any `.esv` emulator saves to a computer.
   Keep the card's original firmware/recovery files.
2. Download only the update file in the row for your cartridge. These releases
   provide the kernel file and optional folder-art pack, not a complete vendor
   `SYSTEM` setup. For a new card, use the `SYSTEM` files from that exact
   cartridge's official kernel package; do not mix models.
3. For DE Rev. A/B, copy `ezkernelnew.bin` to the SD-card root and start the
   cartridge while holding **R** to install it. Do not remove power during an
   update.
4. For Original OMEGA, use the Original OMEGA update procedure with
   `ezkernel.bin`. DSSMM has no physical installation or boot qualification for
   this port; do not assume the DE procedure is safe for it.
5. For BLUE, use the official BLUE update procedure with the sealed
   `ezbluekernel.bin`. Updater acceptance is not physically verified. The
   package is firmware-free: use the official BLUE kernel for FPGA updates.
6. Boot with the exact model's `SYSTEM` files. If moving from another kernel,
   back up first and keep its save files; never replace the whole `SYSTEM`
   folder with files from another cartridge.
7. Copy your own game files into the SD-card folders you plan to use. Firmware
   and artwork packs do not include games or BIOS files.

The Original OMEGA and BLUE ports remain experimental and untested on physical
hardware. Their update, boot, save, plugin, cheat and NOR behavior is
unqualified.

## Add mirrored game artwork

Artwork is separate from emulation: an image for a system does not add an
emulator or make that system's games launch.

1. Install [DS Style Card Companion (DSSCC)](https://github.com/voluptuary/dsscc/releases/latest)
   and see its [user guide](https://github.com/voluptuary/dsscc/blob/main/DS%20Style%20User%20Guide.pdf)
   for artwork sources and custom-image tools.
   In **Custom Pack → Scan SD Card…**, scan the actual SD-card root so the pack
   can mirror the folders containing your games. Enable **Include Game Boy
   Advance files** if you want GBA header/name artwork.
2. Choose both wide and square thumbnail sizes. Select **Mirrored** output
   (this mirrors the ROM folder structure; it does not flip the picture), then
   choose **For: All** or the systems you use, then build. Use DSSCC's image
   selection/provider controls to add or replace custom pictures.
3. Merge the generated `IMGS` contents into `SYSTEM/IMGS` and `IMGS2` into
   `SYSTEM/IMGS2`, preserving all subfolders. Do not create a second nested
   `IMGS` or `IMGS2` directory. When moving a game folder, move its mirrored
   artwork folder too.
4. Extract the release's optional `folder-art.zip` at the SD-card root and
   merge its `SYSTEM` directory. Keep your own same-named custom images.
5. In the kernel's **Settings → Thumbnails**, choose **Title** or **Box**.
   Choose **Off** to hide thumbnails.

Title images are 120×80; Box images are 80×80. Keep transparency in the source
art and let DSSCC export the supported BMP; do not rename a PNG or JPEG to
`.bmp`. Marked transparency uses the `DST1` BMP marker. In a marked image,
RGB555 black (`0x0000`) is transparent, so use a nonzero near-black for visible
black. GBA title art can also use the ROM's four-letter header code; DSSCC's
filename-matched mirrored art works for supported non-GBA systems as well.

## GB/GBC and optional emulator plugins

GB/GBC games use the kernel's built-in Satoru emulator; no separate plugin is
needed. Back up `SYSTEM/SAVER/*.esv` before moving from an older emulator
build; old save-state compatibility is unverified, so prefer in-game battery
saves. Other systems need a PogoShell-compatible plugin obtained from its
author. Copy it to `SYSTEM/PLUG` and name it for the ROM extension plus the
plugin file format. For example, `nes.gba` is a GBA-format plugin for `.nes`
games. The loader also accepts `.bin`, `.mb` and `.mbz` plugin files.

Plugin presence does not guarantee compatibility: a plugin may depend on
card-specific SD, save or rumble services. Runtime plugin behavior on Original
OMEGA and BLUE is not physically qualified. Artwork packs do not contain
plugins, ROMs or BIOS files.
