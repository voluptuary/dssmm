# PocketNES plugin path (native-launch fixture)

- Test: `scripts/test-native-launch-mgba.sh` case `pocketnes-plugin`
  (builder `scripts/build-native-launch-preview.py`, harness
  `tests/native-launch-preview.c`), stock SDL mGBA under Xvfb, no BIOS.
- Staged file: `PocketNES probe (USA).nes`; the fixture FAT seams answer
  `/SYSTEM/PLUG/nes.gba` to `f_stat`/`f_open`.
- Real Original OMEGA kernel path exercised: directory enumeration ->
  `Check_file_type()` plugin typing (type 5, `.gba` plugin) -> A-launch ->
  savefile seam -> `LoadEMU2PSRAM()` plugin and ROM loads ->
  `make_pogoshell_arguments()` -> page-0x200 handoff with bootmode 3
  (recorded in TRACE[3]).
- Expected stage trace (TRACE[1]): 46 (open|read|savefile|FATbuffer; this lane's enumeration sets no opendir bit).
- Seam boundary: payload bytes are zero-filled by the FAT wrappers and
  the boot stops at the page handoff (`SetRompageWithHardReset` /
  `Blue_BootNative` wrapped), exactly like the GBA launch cases in the
  same matrix. This proves the Original OMEGA menu-to-plugin-load control flow
  and argument-block construction; it does not execute the PocketNES
  binary and makes no hardware claim. PocketNES execution itself is
  covered on SuperFW by `test-native-plugins-arm.py` with a generated
  NES ROM and on ezfair by its SD-mGBA PocketNES scenario.
- Result (2026-12-07): all six launch-matrix cases pass on Original OMEGA,
  including `pocketnes-plugin`.
