# PocketNES (built-in)

- PocketNES is built into the Original OMEGA kernel from the vendored source in
  `third_party/pocketnes` (see `scripts/build-pocketnes.sh`); the LZ77
  payload (`pocketnes_lz`, `source/pocketnes_payload.s`) is embedded like
  Satoru. `.nes` files are typed as plugin type 8 by `Check_file_type()`
  with no `/SYSTEM/PLUG` lookup, and `LoadEMU2PSRAM()` decompresses the
  payload to PSRAM, appends the ROM and the PogoShell argument block, and
  hands off with bootmode 3 — the same handoff as a `.gba` PLUG file.
  Generic PLUG loading for other extensions is unchanged.
- Test: `scripts/test-native-launch-mgba.sh` case `pocketnes-plugin`
  (builder `scripts/build-native-launch-preview.py`, harness
  `tests/native-launch-preview.c`), stock SDL mGBA under Xvfb, no BIOS.
  The fixture `f_stat` always misses, proving the launch needs no PLUG
  file. Expected stage trace (TRACE[1]): 46
  (open|read|savefile|FATbuffer; this lane's enumeration sets no
  opendir bit), TRACE[3] = 3 (bootmode).
- Seam boundary: payload bytes are zero-filled by the FAT wrappers and
  the boot stops at the page handoff (`SetRompageWithHardReset`
  wrapped), exactly like the GBA launch cases in the same matrix. This
  proves the Original OMEGA menu-to-plugin-load control flow and argument-block
  construction; it does not execute the PocketNES binary and makes no
  hardware claim. PocketNES execution itself is covered on SuperFW by
  `test-native-plugins-arm.py` with a generated NES ROM and on ezfair by
  its SD-mGBA PocketNES scenario.
- Result (2026-12-07): all six launch-matrix cases pass on Original OMEGA, including
  `pocketnes-plugin`. Kernel image 1,953,392 bytes (143,760 below the
  2 MiB limit).

Historical space note (2026-12-07): embedding PocketNES (122,088-byte LZ payload) alongside
Satoru required reclaiming ROM space. The Help page backgrounds
(`gImage_HELP_DARK`/`BLANK`) are only rendered after user interaction, so
they are now stored LZ77-compressed (`images/{dark,blank}/HELP_lz.h`,
18,524 bytes total versus 153,600 raw; generator/checker:
`scripts/generate-help-backgrounds.py`, test:
`scripts/test-help-background-host.sh`) and materialized into the
file-cache buffer by `Launcher_ImageHELP()` with thumbnail-cache
invalidation. Decompression is lossless — pixels are byte-identical to
the raw grit arrays kept in `HELP.h`/`HELP.bmp`. The boot-path SD_LIST
backgrounds remain raw.
