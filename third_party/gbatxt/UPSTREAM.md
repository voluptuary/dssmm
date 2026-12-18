# GBAtxt vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`main` at commit `cac5f360a2a0abeb62a290f7549d7bcfc905fd4c`
(GBAtxt v1.0.1, same-tag fix 15; source tree `d4d7002`), directory
`gbatxt/`:

- `Makefile`, `main.c`, `sc_disk.c`, `edgba_stub.c`, `ffconf.h`,
  `startup.S`
- `font8x8n.h` (PocketNES font, menus/browser)
- `font_dssmm.h` (baked DSSMM kernel ASCII font, editor text) and
  `LICENSE-dssmm-font-apache-2.0.txt`
- `README.md`

`main.c` is GPL-2.0-or-later (SPDX header); the baked DSSMM font
is Apache-2.0 (see the license file beside it). The editor code
is original to pogo.gba, adapted from that repository's
GBAvid/GBAmp3 skeleton. The SD/FatFs layer is the shared gbaSD
tree from `../gbavid/gbaSD` in the vendored GBAvid tree
(`third_party/gbavid/gbaSD`, GPL-3.0-or-later); lane build
scripts stage both trees as siblings so the upstream
`../gbavid/gbaSD` layout resolves unchanged. The EverDrive
driver is stubbed upstream (`edgba_stub.c`): only EZ-Flash and
SuperCard data paths are live, matching the DSSMM kernels.

No DSSMM modifications are carried: the lane builds are
byte-identical to the upstream v1.0.1 release binary
(`current/txt.gba`, 35,748 bytes, sha256
`b54e2979c2275408203efadf6c78e411b121e6b3402f24510f55b7bc371afe7c`).

Imported 2026-12-16 for the 8.5.0 plugin refresh. DSSMM does not
fetch GBAtxt during a build; each kernel lane's
`scripts/build-gbatxt.sh` copies the trees to a temporary
directory and builds locally with devkitARM. Generated `.elf`,
`.gba` and build directories are never committed.

Refresh (2026-12-17): imported the v1.0.1 same-tag audit at
`c2f6eba`, including bounds-safe cursor/undo handling, failed read and
close reporting, path/ABI limits, and safer SuperCard write handling.
The embedded font and lane-specific card code remain as documented.
