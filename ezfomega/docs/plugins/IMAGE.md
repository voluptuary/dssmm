# Built-in image viewer

Development builds embed the JPG/BMP/GIF/PNG viewer plugin from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) (`main`
at `26e45aa`, `image/` directory, GBA Image Viewer 1.0.4) as a
built-in PogoShell payload, like Satoru and PocketNES. The
corresponding source is the vendored tree in `third_party/image`
(building against the already-vendored `third_party/gbavid/gbaSD`);
the kernel build copies those trees and builds the plugin with
devkitARM. It does not use the network. Generated plugin images stay
in the build directory. See `third_party/image/UPSTREAM.md` for the
pin and licensing (plugin GPL-2.0-or-later; TJpgDec under ChaN's
terms; gbaSD/FatFs as in `third_party/gbavid/UPSTREAM.md`).

- `.jpg`, `.jpeg`, `.png`, `.gif` and `.bmp` files are typed as
  built-in plugin type 9 by `Check_file_type()` with no
  `/SYSTEM/PLUG` lookup, and are shown with the existing system
  `icon_IMG` icon. `LoadEMU2PSRAM()` decompresses the payload to
  PSRAM, appends the image file and the PogoShell argument block
  (including the third full-path string), and hands off with
  bootmode 3 — the same handoff as a `.gba` PLUG file. Generic PLUG
  loading for other extensions is unchanged.
- The viewer fits images to the screen preserving aspect, toggles
  fit/stretch with SELECT, zooms 2x per A press up to native size,
  scrolls with the D-pad, and opens its menu with L+R (Exit returns
  to the kernel menu). Oversize-for-append images stream from SD by
  the kernel-passed full path. Baseline color JPEG only; progressive
  and grayscale JPEGs and images over 4096 px / 6 megapixels or
  14 MiB show the viewer's own message screens. See
  `third_party/image/README.md` for the full format/controls list.
- Like the other built-in plugins, launching goes through the
  kernel's normal savefile stage (a `.esv` identity in `/SYSTEM/
  SAVER`); the viewer itself keeps no save state.

## Software verification

- `make verify-ezfomega` passes and includes
  `tests/test-image-payload.py`: it checks the exact linked
  93,072-byte payload after LZ77 decode, the type-9 loader bounds
  (both valid and invalid header cases) and the
  image-extension-to-type-9 mapping.
- `scripts/test-native-launch-mgba.sh` includes an `image-plugin`
  case (`.png` staged with `f_stat` always missing, proving no PLUG
  file is needed): the real menu resolves the file and reaches the
  bootmode-3 plugin handoff in stock SDL mGBA 0.10.1 under Xvfb, no
  BIOS. The fixture stops at the page handoff like the other
  launch cases; it does not execute the viewer binary.
- Viewer decoding/rendering itself is covered by the vendored host
  tests (`third_party/image/tests/run-host-tests.sh`, 168 checks)
  and by the pogo.gba mGBA harnesses recorded in
  `third_party/image/README.md` (appended fit rendering per format
  on all six kernel profiles, including this lane's fat32 render).
- Kernel image after this change: 1,953,392 bytes, 144,360 bytes
  below the 2 MiB limit. Fitting the payload also restored the
  historical `-ffunction-sections -fdata-sections` /
  `--gc-sections` flags the Original Omega production Makefile
  carried before the shared-tree port (dead-section collection
  only; no code-generation change). No physical-cartridge
  qualification was performed (this lane is hardware-untested).
