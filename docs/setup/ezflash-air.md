# First-time setup: EZ-FLASH AIR

AIR is a separate, experimental lane. No DSSMM AIR release is published, the
owner cannot test this hardware, and installation, boot, saves, plugins and NOR
behavior have no physical qualification. Do not use an OMEGA-family kernel or
its update instructions on AIR.

## Package status

The repository can assemble an AIR update package locally with
`make -C ezfair package`; the output is `ezfair/build-package/ezairkernel.bin`.
That development output is not a published or hardware-qualified release.
There is no supported first-time installation procedure to recommend yet. Use
an AIR update only when its source and installer are understood and the owner
has authorized physical qualification. See the [AIR image layout and package
workflow](../../ezfair/docs/image-bin-framework.md) for asset handling; it
preserves the pinned FPGA/LX16 region.

If you already have an owner-authorized DSSMM AIR test package:

1. Back up the complete AIR SD card and saves. Keep AIR's own `SYSTEM` files
   and use only the AIR package and official AIR update process.
2. Never substitute `ezkernelnew.bin`, `ezkernel.bin` or `ezbluekernel.bin`.
3. Do not interrupt an update, save or NOR operation. Stop if the updater or
   card model is uncertain.

## Artwork

AIR's SD browser supports mirrored artwork and DSSMM marked transparency.
Artwork still does not provide an emulator.

1. Copy your own game files into the SD-card folders you intend to use.
   Firmware and artwork packs do not include games or BIOS files.
2. Use [DSSCC](https://github.com/voluptuary/dsscc/releases/latest) and its
   [user guide](https://github.com/voluptuary/dsscc/blob/main/DS%20Style%20User%20Guide.pdf)
   to scan the SD-card root, enable the systems and GBA files you want, choose
   both wide and square sizes, select **Mirrored** output, and build the pack.
   Mirrored output follows the ROM folder structure.
3. Merge the generated `IMGS` files into `SYSTEM/IMGS` and `IMGS2` into
   `SYSTEM/IMGS2`, preserving subfolders. DSSCC output is BMP; renaming PNG or
   JPEG files is not conversion.
4. In the AIR SD browser, press **SELECT** to cycle **Off**, **Title** and
   **Box**. **START+SELECT** toggles the static carousel. Title art is
   120×80; Box art is 80×80. The image workflow describes the pinned asset
   layout.

For custom transparent images, keep transparency in the source art and use
DSSCC's generated output. AIR recognizes the `DST1` marker; in marked RGB555
art, `0x0000` is transparent and a nonzero near-black remains visible.

## Other systems and plugins

The development AIR package stages Satoru v2.0 separately. Copy
`SYSTEM/PLUG/gb.gba` and `SYSTEM/PLUG/gbc.gba` from `ezfair/build-package/`
to those same paths on the SD card for Game Boy and Game Boy Color.
The published v8.5.0 package has its own built-in Satoru.
AIR plugin tests exercise the software loader; cartridge execution is
still untested.
