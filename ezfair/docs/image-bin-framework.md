# AIR `image.bin` framework

This document explains how EZ-FLASH AIR UI assets are packaged and how to edit
them safely. It is for agents starting from zero on the `ezfair` lane.

## What `image.bin` is

The installable AIR update is:

```text
[ezairkernel.gba payload][zero padding to 0x100000][image.bin]
```

- `ezairkernel.gba` is the kernel payload built from `ezfair/source`.
- `image.bin` is 1,074,848 bytes (0x1066A0). It contains UI graphics at fixed
  offsets and an LX16/FPGA tail at the end.
- The upstream EZ-FLASH repo ships `image.bin` as a prebuilt blob; it does not
  include editable image source files. We can rebuild it by preserving the
  LX16 tail and replacing the UI region.

## Safety invariant

**Never change the LX16/FPGA tail unless you intentionally replace it with a
known-good upstream tail.**

- LX16 offset: `0x95000` in `image.bin`
- LX16 size: `0x716A0`
- LX16 SHA-256: `f2416cacb492792bb2c56a7df864b88c7b2f0069c83cda7eea6c74cd00037f67`
- Pinned upstream `image.bin` SHA-256: `a97a46124faf5a73dda597c1d047ac1b1e020fee22b6431d1d8ce326a778c101`

`scripts/image_bin_tool.py` and `scripts/package_air.py` reject a corrupted LX16
tail. Custom UI is allowed; corrupted FPGA tail is not.

## Layout

Offsets are relative to the start of `image.bin`. GBA image regions are 15-bit
BGR555 little-endian, 2 bytes/pixel.

| Region | Offset | Size | Format |
| --- | ---: | ---: | --- |
| Chinese_manual | 0x00000 | 9800 | raw |
| English_manual | 0x02648 | 9800 | raw |
| splash | 0x04C90 | 76800 | 240x160 BGR555 |
| NOR | 0x17890 | 76800 | 240x160 BGR555 |
| SD | 0x2A490 | 76800 | 240x160 BGR555 |
| SET | 0x3D090 | 76800 | 240x160 BGR555 |
| HELP | 0x4FC90 | 153600 | raw (two 240x160 screens) |
| RECENTLY | 0x75490 | 76800 | 240x160 BGR555 |
| NOTFOUND | 0x88090 | 19200 | 120x80 BGR555 |
| icon_gba | 0x8CB90 | 448 | 16x14 BGR555 |
| icon_folder | 0x8CD50 | 448 | 16x14 BGR555 |
| icon_other | 0x8CF10 | 448 | 16x14 BGR555 |
| icon_FC | 0x8D0D0 | 448 | 16x14 BGR555 |
| icon_GB | 0x8D290 | 448 | 16x14 BGR555 |
| icon_nor | 0x8D450 | 448 | 16x14 BGR555 |
| MENU | 0x8D610 | 28160 | 128x110 BGR555 |
| colors | 0x94410 | 32 | raw (u16 color table) |
| gap_tail_ui | 0x94430 | 3024 | raw |
| LX16 | 0x95000 | 464544 | raw, pinned |

The color table includes `gl_color_text`, `gl_color_selectBG_sd`,
`gl_color_selectBG_nor`, `gl_color_cheat_black`, `gl_color_MENU_btn`,
`gl_color_selected`, `gl_color_cheat_count`, `gl_color_NORFULL`,
`gl_color_btn_clean`.

## Quick workflow

Run from repo root. You need the pinned upstream `image.bin` as the base for
the LX16 tail. In this environment it may be at
`/tmp/dssmm-ezairkernel-upstream/image.bin`; otherwise use `AIR_ASSETS` or
`make -C ezfair package`'s `--fetch` behavior separately.

```sh
# 1) Extract editable assets
make -C ezfair image-extract AIR_UPSTREAM=/tmp/dssmm-ezairkernel-upstream/image.bin
# output: ezfair/build-image/image/  (PNGs, .bin, manifest.json, colors.json)

# 2) Edit files in build-image/image/
#    - PNGs must keep the exact dimensions.
#    - Raw .bin files must keep the exact byte size.
#    - colors.bin/colors.json can be edited carefully for UI color slots.

# 3) Rebuild and verify
make -C ezfair image-build AIR_UPSTREAM=/tmp/dssmm-ezairkernel-upstream/image.bin
make -C ezfair image-verify
# output: ezfair/build-image/image.bin

# 4) Build installable package with custom UI
make -C ezfair package AIR_ASSETS=build-image/image.bin
# output: ezfair/build-package/ezairkernel.bin
```

Direct tool usage:

```sh
python3 ezfair/scripts/image_bin_tool.py extract --upstream UPSTREAM.bin --out DIR
python3 ezfair/scripts/image_bin_tool.py build --dir DIR --upstream UPSTREAM.bin --out image.bin
python3 ezfair/scripts/image_bin_tool.py verify image.bin
```

## Adapting for DS-style parity

To make AIR look like other DSSMM kernels, the main visible work is replacing
the UI image regions. Keep these constraints in mind:

- **Dimensions/formats are fixed** by code offsets in `ezfair/source/ez_define.h`.
  If you change an asset's size, you must update offsets/sizes everywhere and
  rebuild carefully.
- **BGR555** means 5 bits per RGB channel; colors are quantized. The tool
  normalizes bit15 to 0 for BG bitmap images.
- **Selection/highlight behavior** is code-driven in `ezfair/source/ezkernelnew.c`;
  backgrounds alone won't fully change behavior.
- **LX16 tail must stay intact**. Do not overwrite 0x95000+ with UI data.
- **ROM budget**: payload must stay below 1 MiB (asset boundary at 0x100000).
  EWRAM is tight (~8.4 KB static free at last check) - avoid large new BSS.
- **Hardware untested**: the owner cannot test AIR hardware. Emulator/host
  checks are not hardware qualification.

## Testing

```sh
make verify-ezfair
```

`verify-air.sh` runs payload checks, the host suite (including
`test-image-bin-host.sh`), package smoke (if local upstream image.bin found),
and mGBA FAT32 fixture. For visual checks, build the mGBA fixture with custom
assets:

```sh
python3 ezfair/scripts/build-air-mgba.py \
  --sd-image /tmp/opencode/air-demo-sd.img \
  --assets build-image/image.bin
# run with mGBA under xvfb to inspect screens
```

## Files

- `ezfair/scripts/image_bin_tool.py` - extract/build/verify tool
- `ezfair/scripts/package_air.py` - package assembler; verifies LX16 tail
- `ezfair/scripts/build-air-mgba.py` - mGBA fixture builder; accepts `--assets`
- `ezfair/scripts/test-image-bin-host.sh` - round-trip/LX16 guard host test
- `ezfair/source/ez_define.h` - gImage offsets and color slots
- `ezfair/tests/test-air-payload.py` - payload/package layout tests
