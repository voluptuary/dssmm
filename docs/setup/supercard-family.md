# First-time setup: SuperCard family

Choose the firmware for the exact cartridge. The wrong image can brick a
cartridge. SuperCard Rumble and CompactFlash models are not supported.

| Cartridge | DSSMM release file |
| --- | --- |
| SuperCard SD | `superfw-sd.fw` |
| SuperCard Lite (not Lite Rumble) | `superfw-lite.fw` |
| SuperChis / SuperChis Prime | `superfw-chis.fw` |

Use the [DSSMM SuperFW 8.4.3 release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-superfw).
Only earlier Build 822 has board-identified owner hardware observations on
SuperChis Prime v1.0. SuperCard SD and Lite remain physically unqualified; the
current build is not hardware-qualified by its software tests.

## Install SuperFW

1. Back up the SD card, saves and original firmware before flashing. Confirm
   the cartridge variant with the [official identification guide](https://superfw.davidgf.net/docs/download/download/#identify-your-cartridge).
2. Follow [SuperFW's firmware flashing guide](https://superfw.davidgf.net/docs/install/flash/)
   for your console and starting firmware. It describes both GBA and DS
   flashing methods; do not interrupt a flash. When flashing through the
   original GBA firmware, its documented preparation requires a non-HC SD card
   formatted FAT16 or FAT32. The DS flash-tool method has separate prerequisites.
3. Select the matching `.fw` file above. Do not use an SD/Lite image for
   SuperChis or vice versa. If the variant is unclear, stop and identify it
   before flashing. The linked upstream guide describes SD and Lite; use a
   Chis/Prime-specific procedure for `superfw-chis.fw`, and do not infer one
   from the SD/Lite instructions.
4. Boot the new firmware and let its first-start storage migration finish.
   Existing `.superfw` data is merged into `SYSTEM`; conflicts stop startup for
   manual recovery. Keep the backup until games and saves are confirmed.
5. Copy your own game files into the SD-card folders you plan to use. Firmware
   and artwork packs do not include games or BIOS files.

SuperFW supports modern storage filesystems once running, but the original
firmware's flashing requirements still apply to that installation method.
SuperChis Prime has no hardware RTC or rumble, so its themes change manually.

## Add mirrored artwork

1. Install [DSSCC](https://github.com/voluptuary/dsscc/releases/latest) and
   see its [user guide](https://github.com/voluptuary/dsscc/blob/main/DS%20Style%20User%20Guide.pdf)
   for artwork sources and custom-image tools. Open **Custom Pack → Scan SD
   Card…** and choose the actual SD-card root.
2. Choose **Wide and square** sizes, enable **Include Game Boy Advance files**
   if needed, choose **For: All** or the systems you use, review the matches,
   use **Set Image…** for custom replacements, select **Mirrored** output, then
   build. For GBA, this name-matched pack is required for ROM-filename artwork;
   the older GBA-code-only pack is not a substitute.
3. Merge generated `IMGS` into `SYSTEM/IMGS` and `IMGS2` into `SYSTEM/IMGS2`,
   preserving subfolders. Keep the ROM and its mirrored artwork paths together.
4. Optionally extract the release's `folder-art.zip` at the SD root and merge
   its `SYSTEM` folder. Preserve your own same-named `CUSTOM` artwork.
5. Choose **Settings → Interface → Artwork**, select **Title** or **Box**, and
   leave the submenu to save. **Start** opens the Start screen from the SD
   browser.

Generated transparent artwork is supported, though this early renderer reduces
color precision. Keep transparency in the source art and let DSSCC export the
BMP; do not just rename an image file. Title art is 120×80 and Box art is
80×80. For individual overrides, use `SYSTEM/IMGS/CUSTOM` for Title and
`SYSTEM/IMGS2/CUSTOM` for Box, keeping the ROM's exact filename stem.

## Optional emulator plugins

GB/GBC uses built-in Satoru. Back up `.esv` files before moving from an older
emulator build; old save-state compatibility is unverified, so prefer in-game
battery saves. For another system, use a PogoShell-compatible plugin from its
author and copy it to `SYSTEM/PLUG`. The plugin basename is the game extension:
`nes.gba` handles `.nes`, for example; `.bin`, `.gba`, `.mb` and `.mbz` plugin
formats are recognized. When multiple formats share a basename, `.bin` is
tried first, then `.gba`, `.mb` and `.mbz`.

The loader supports the portable PogoShell launch format, not every plugin's
card-specific SD, save or rumble behavior. See
[plugin compatibility notes](../../superfw/docs/PLUGIN-COMPATIBILITY.md).
Atari 2600 has no bundled emulator; its separate plugin work is at
[`pogo.gba`](https://github.com/voluptuary/pogo.gba). An icon or artwork match
does not mean an emulator is included. DSSMM does not distribute commercial
ROMs or BIOS files.
