# Built-in image viewer (SuperFW)

SuperFW bundles the JPG/BMP/GIF/PNG viewer plugin from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
(`main` at `26e45aa`, `image/` directory, GBA Image Viewer 1.0.4)
as the `IMGV` vfile asset, alongside the bundled Satoru (`GCEM`),
PocketNES (`PNES`), Atari2600 (`A260`) and GBAvid (`GBAV`) payloads
on all three boards except Lite, where the image viewer is
PLUG-staged instead (GBAmp3 bundles there in its place since
2026-12-16; stage `image.gba` in `/SYSTEM/PLUG` on Lite). The corresponding source is the vendored tree
in `third_party/image` (building against the already-vendored
`third_party/gbavid/gbaSD`); `scripts/build-image.sh` builds the
plugin in a scratch copy with devkitARM and the result is
UPKR-compressed into the flash tail like the other bundled cores.
No network is used and generated images are never committed. See
`third_party/image/UPSTREAM.md` for the pin and licensing.

- `.jpg`, `.jpeg`, `.png`, `.gif` and `.bmp` map in `emu.c` to the
  portable PogoShell loader (`load_pogo_plugin`), so a
  `/SYSTEM/PLUG/<ext>.bin/.gba/.mb/.mbz` file still overrides the
  bundled viewer per extension, exactly like `.agv`/`.a26`. The
  browser shows the new `ICON_IMAGE` system icon (16x16 picture
  frame in the native cartridge-icon style; see
  `assets/icons/image-source.json`).
- The appended layout follows the shared 14 MiB PogoShell SDRAM
  budget (`src/pogo_plugin.c`); a larger image launches the plugin
  alone and the viewer streams the file from SD by the
  kernel-passed full path, as it does for oversize `.agv` files.
- The viewer fits images to the screen preserving aspect, toggles
  fit/stretch with SELECT, zooms 2x per A press up to native size,
  scrolls with the D-pad, and opens its menu with L+R (Exit returns
  through the verified PogoShell return path). Baseline color JPEG
  only; oversize/unsupported files show the viewer's own message
  screens. See `third_party/image/README.md` for the full list.
- Launching follows the existing portable-plugin path in
  `start_emu_game()` (recents and SRAM save preparation included),
  unchanged from `.agv`/`.a26`.

## Software verification

- `scripts/test-native-plugins-arm.py --native-image` runs the
  actual linked loader under Unicorn for all five extensions with
  no PLUG file on the synthetic card: it asserts the bundled
  `IMGV` payload is unpacked byte-for-byte (allowing only the
  loader's known WAITCNT adaptation), the appended gamebytes and
  the PogoShell ABI block, halfword-only cartridge writes and the
  stack guard. It runs per board from `scripts/build.sh`.
- `scripts/test-boot-resources-arm.py` asserts the exact bundled
  tag sets including `IMGV`; the cartridge-icon suites
  (`test-cartridge-icons.sh`, `test-icon-resources-arm.py`) cover
  `ICON_IMAGE` pixels, palette sharing and extension routing.
- Viewer decoding/rendering itself is covered by the vendored host
  tests (`third_party/image/tests/run-host-tests.sh`, 168 checks)
  and by the pogo.gba mGBA harnesses recorded in
  `third_party/image/README.md` (appended fit rendering per format
  on the SuperFW SD/Lite/Chis profiles).
- Board images at Build 1513 (dirty-tree verification builds,
  including the later SFXD sound asset): SD 473,600/524,288 bytes
  (50,688 spare), Lite 474,112/507,904 (33,792 spare), Chis
  2,054,656/2,097,152 (42,496 spare); the compressed `IMGV`
  payload is 38,076 bytes.
- No physical SuperCard qualification is claimed for this feature;
  SD/Lite remain physically unqualified in general.
