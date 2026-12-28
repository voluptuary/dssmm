# AIR `image.bin` layout and editing

The AIR update is the GBA payload padded with zeros to offset `0x100000`,
followed by the 1,074,848-byte (`0x1066A0`) asset segment. The kernel reads UI
assets directly from GBA ROM at `0x08100000` plus the offsets below. The
production packager uses the existing AIR linker layout and validates the GBA
header, payload boundary, asset size and LX16 hash before replacing the output.

The asset base is EZ-FLASH Team's `image.bin` from upstream
`ceab997cce40f87d99e03dd807818520c577b00a`. The full image hash is
`a97a46124faf5a73dda597c1d047ac1b1e020fee22b6431d1d8ce326a778c101`.
The LX16 starts at `0x95000`, occupies `0x716A0` bytes, and must match SHA-256
`f2416cacb492792bb2c56a7df864b88c7b2f0069c83cda7eea6c74cd00037f67`.
The editor reuses those FPGA bytes from the pinned base. Custom packages
must pass the same LX16 check.

## Asset regions

| Region | Offset | Bytes | Representation |
| --- | ---: | ---: | --- |
| Chinese_manual | 0x00000 | 9800 | 70×70 |
| English_manual | 0x02648 | 9800 | Stock 70×70 slot; DSSMM packages store Info logos here |
| splash | 0x04C90 | 76800 | 240×160 |
| NOR | 0x17890 | 76800 | 240×160 |
| SD | 0x2A490 | 76800 | 240×160 |
| SET | 0x3D090 | 76800 | 240×160 |
| HELP | 0x4FC90 | 76800 | 240×160 |
| help_reserved | 0x62890 | 76800 | Raw, no active kernel reference |
| RECENTLY | 0x75490 | 76800 | 240×160 |
| NOTFOUND | 0x88090 | 19200 | 120×80 |
| icon_gba | 0x8CB90 | 448 | 16×14 |
| icon_folder | 0x8CD50 | 448 | 16×14 |
| icon_other | 0x8CF10 | 448 | 16×14 |
| icon_FC | 0x8D0D0 | 448 | 16×14 |
| icon_GB | 0x8D290 | 448 | 16×14 |
| icon_nor | 0x8D450 | 448 | 16×14 |
| MENU | 0x8D610 | 28160 | 128×110 |
| colors | 0x94410 | 32 | Raw little-endian color words |
| gap_tail_ui | 0x94430 | 3024 | Raw |
| LX16 | 0x95000 | 464544 | Pinned FPGA data |

The bitmap regions use little-endian BGR555. Export produces RGB PNGs and
`.bit15` sidecars, with one byte per pixel holding bit 15. Rebuild uses the
sidecars to preserve source words and quantizes edited RGB pixels to five bits
per channel. Keep the region dimensions and raw file sizes fixed. The host
suite checks the layout against `source/ez_define.h`.

The named `bgr555` values in `colors.json` override their slots in
`colors.bin`. The `rgb` and `offset` fields are for reference. Remove
`colors.json` to use a directly edited `colors.bin`. The file icons use
`gl_color_text` as their transparent color. If you change that color, update
the transparent pixels in the associated icons as well.

## Build and edit

Standard package generation uses Python and Pillow. From the repository root:

```sh
make -C ezfair package
```

This generates `ezfair/build-package/ezairkernel.bin` with the DSSMM AIR
splash, browser, settings, help, Recents and dialog backgrounds. Use
`AIR_UPSTREAM=/absolute/path/to/stock/image.bin` for an offline build, or place
the pinned file at `ezfair/.upstream/image.bin`. Otherwise, the packager
downloads the pinned base. Use `AIR_ASSETS=/absolute/path/to/image.bin` to
package a finished asset image, including the original stock image. Packaging
adds the two required Info logos to the unused stock English-manual slot,
preserving all bytes outside the logo data and the fixed FPGA offset. The
logo data uses an `EZL1` header, a 256-entry BGR555 palette, and two top-down
128×24 indexed images derived from `docs/media/ez-flash.bmp` (Light) and
`docs/media/ez-flash-logo.bmp` (Dark). Info draws a one-pixel outline outside
the image: black in Light and white in Dark.

To edit the DSSMM assets:

```sh
make -C ezfair image-theme
make -C ezfair image-extract AIR_ASSETS=build-image/image.bin
# Edit the PNGs and colors.json in ezfair/build-image/image/.
make -C ezfair image-build
make -C ezfair image-verify
make -C ezfair package AIR_ASSETS=build-image/image.bin
```

Use `AIR_UPSTREAM` as above for offline theme generation and rebuild.
`image-extract` without `AIR_ASSETS` exports the pinned stock image.
Extraction from an explicit image verifies its size and FPGA tail and uses
that image as the source of all editable regions.

## SD artwork

Press SELECT in the SD browser to cycle through Off, Title and Box. AIR
updates the shared settings when `View mode` is present. Older cards
without that key retain the cartridge settings shortcut.
Box centers 80×80 art from `/SYSTEM/IMGS2`; Title draws 120×80 art from
`/SYSTEM/IMGS`.

Legacy AIR artwork settings retain their meanings. An existing Off
setting stays off. An existing enabled setting follows `Thumbnails` in
`/SYSTEM/SETTINGS.TXT` and defaults to Title when the key is absent. An
explicit selection in DSSMM AIR takes precedence at the next boot. Stock AIR
firmware reads these explicit Title and Box values as Off.

GBA, GB, GBC and NES look for `<ROM directory>/<ROM filename stem>.bmp`
below the selected root. AIR resolves visible FAT names even when the browser
opens a ROM by its short alias. For GBA, the game-code file beneath the
selected root is the next candidate, followed by the stock Title image under
`/IMGS`. For example, code `ARFX` resolves to `A/R/ARFX.bmp` beneath the
applicable root. The regular NOR list and NOR carousel use the GBA game
code stored in each eligible NOR entry. Entries without matching artwork
keep their text and icon presentation.

DSSMM artwork uses the renderer-ready 16-bit BGR555 bitmap layout. In files
marked `DST1` at header bytes 6–9, the word `0x0000` reveals the browser
background and `0x8000` draws opaque black. Unmarked artwork retains its
opaque rendering.

## Start and appearance

Press START in SD or NOR to open Start. The D-pad selects a tile and A
opens it. Use B or START to return to the browser. SELECT on Start toggles
the originating SD entry in Favorites. START+SELECT in the SD browser
continues to switch the carousel.

The DSSMM package opens Start by default and uses Light with Pale Blue.
Theme and Color tiles cycle Light, Dark and Auto and the sixteen DE accent
names. Auto uses the RTC when loading or changing the setting. AIR recolors
the DSSMM bitmap palette and preserves artwork and cartridge resources.
Start writes Theme and Color to `/SYSTEM/SETTINGS.TXT`. The SD keys
take precedence. Older saved appearance values are used if the matching SD
keys are absent. AIR displays US English and keeps DE's `Colour` key on
disk for compatibility. It also accepts `Color` on input.

## Settings

Open Settings from Start, or press R from the SD browser. A or Right
opens a category or applies the next value. Left applies the previous
value and B goes back. Interface includes the clock, language, Theme,
Color, View mode, View options, and Boot to. View options contains
Thumbnails and Wrap list. Games contains add-ons and autosave. Hardware
contains Mode B. System shows model and setup information.

AIR creates `/SYSTEM` as needed and stages a replacement for
`SETTINGS.TXT` before moving the previous file aside. It preserves
comments and keys outside the edited items. `Boot to` supports Start, SD,
NOR, Recents and Favorites. AIR recognizes the DE values `List`,
`List + art`, `Horizontal` and `Vertical` for `View mode`. Both
carousel names currently render AIR's single carousel layout.

## Verification

`make verify-ezfair` checks synthetic exact round-trips, RGB and color edits,
size failures, corrupted LX16 rejection and the theme's byte boundaries
offline. The mGBA test runs the linked kernel against a synthetic FAT32 disk
and verifies the themed SD selection, Recents navigation, artwork fallbacks
and Box transparency in VRAM. It also opens a seeded Favorite and exercises
Favorite add/remove and persistence through FatFs using a bounded SRAM-backed
SD write overlay. It checks Title and Box artwork in the NOR list with a
synthetic catalog, including the full-width redraw when artwork is absent.
The verifier checks the assembled package when a local pinned asset or
explicit custom image is available. With the pinned stock base, it replays
the exact packaged DSSMM assets in mGBA. Physical
installation and cartridge operation remain unqualified. Image-tool fixtures
also verify that successful and rejected edits leave the pinned source image
byte-identical.
