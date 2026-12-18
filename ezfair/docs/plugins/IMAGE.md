# Built-in image viewer (AIR)

The AIR kernel embeds the JPG/BMP/GIF/PNG viewer plugin from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
(`main` at `26e45aa`, `image/` directory, GBA Image Viewer 1.0.4)
as a built-in PogoShell payload next to Satoru and PocketNES. The
corresponding source is the vendored tree in `third_party/image`
(building against the already-vendored `third_party/gbavid/gbaSD`);
the kernel build copies those trees and builds the plugin with
devkitARM. It does not use the network. Generated plugin images
stay in the build directory. See `third_party/image/UPSTREAM.md`
for the pin and licensing.

- `.jpg`, `.jpeg`, `.png`, `.gif` and `.bmp` files typed by
  `Check_file_type()` as type 8 launch the built-in viewer through
  `Air_LoadBuiltinPlugin2NOR()` (NOR catalog name "IMAGE VIEWER",
  PogoShell command `img.gba`), exactly like PocketNES type 3.
  AIR resolves `/SYSTEM/PLUG/<ext>.*` before built-ins, so a user
  PLUG plugin for an extension still overrides the built-in viewer,
  consistent with every other AIR built-in. List and carousel rows
  use a DSSMM `icon_IMG` system icon embedded in the kernel
  (`source/icon_IMG.h`, copied from the DE asset).
- The viewer fits images to the screen preserving aspect, toggles
  fit/stretch with SELECT, zooms 2x per A press up to native size,
  scrolls with the D-pad, and opens its menu with L+R. Baseline
  color JPEG only; oversize/unsupported files show the viewer's
  own message screens. Unlike the EZ-FLASH lanes, the AIR loader
  has no plugin-only streaming fallback: an image that with the
  plugin does not fit the contiguous NOR allocation is rejected
  with the NOR-full path instead of being truncated or launched
  without its data. The viewer keeps no save state, and AIR skips
  the `.esv` savefile stage for type 8 (no save file, no
  save-back prompt on NOR boot).
- See `third_party/image/README.md` for the full format and
  controls list.

## Software verification

- `make verify-ezfair` passes. Its mGBA SD fixture includes
  scenario 26 (`--image-test` in `scripts/build-air-mgba.py`): a
  `.jpg` is staged with no `PLUG/jpg.*` present, the real SD menu
  launches it, and the fixture asserts the PogoShell argument
  block (`/img.gba`, `/TEST.JPG`, aligned payload cmdsize from the
  linked `image_lz`, exact file size) in stock SDL mGBA 0.10.1
  under Xvfb, no BIOS. The fixture asserts the NOR handoff only;
  it does not execute the viewer binary or model NOR flash.
- Viewer decoding/rendering itself is covered by the vendored host
  tests (`third_party/image/tests/run-host-tests.sh`, 168 checks)
  and by the pogo.gba mGBA harnesses recorded in
  `third_party/image/README.md`.
- Kernel image after this change: 1,026,144 bytes, 22,432 bytes
  below the 1 MiB AIR asset boundary. No physical-cartridge
  qualification was performed; the owner cannot test this lane on
  hardware.
