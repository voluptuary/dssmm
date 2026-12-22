# GBAtxt vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`main` at commit `75ef05ab438abea66e63bb92d85a47aba8314b9a`
(GBAtxt v1.0.2), directory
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

The lane builds compile the checked-in source with devkitARM. Upstream
v1.0.2 adds the save guard (do not overwrite an original file after loading
only the editor’s 128 KiB prefix) and keeps the menu open with the error when
a requested save fails, plus its save-path fixes. DSSMM retains its
card-specific disk layer and build integration.

Imported 2026-12-16 for the 8.5.0 plugin refresh. DSSMM does not
fetch GBAtxt during a build; each kernel lane's
`scripts/build-gbatxt.sh` copies the trees to a temporary
directory and builds locally with devkitARM. Generated `.elf`,
`.gba` and build directories are never committed.

Refresh (2026-12-17): imported the v1.0.1 same-tag audit at
`c2f6eba`, including bounds-safe cursor/undo handling, failed read and
close reporting, path/ABI limits, and safer SuperCard write handling.
The embedded font and lane-specific card code remain as documented.

Refresh (2026-12-18): current GBAtxt pin is v1.0.2 at
`75ef05ab438abea66e63bb92d85a47aba8314b9a`, including the upstream save-path
fixes and matching `current/` release payload. The lane build scripts now
pin this full source commit; SuperCard and EZ-FLASH disk paths remain the
vendored DSSMM adaptations documented above.

Refresh (2026-12-22): GBAtxt v1.0.3 from pogo.gba `aea47502` (release
build; also `d0a91c06` wrap comment and disk_ioctl contract). Merged by
commit, not version. All five lane verifiers passed.
