# EZ-FLASH AIR provenance and credits

The initial AIR lane is based on [EZ-FLASH Team's ezairkernel](https://github.com/ezflash-team/ezairkernel), pinned at `ceab997cce40f87d99e03dd807818520c577b00a`. Its Apache-2.0 license is retained in `LICENSE`. DSSMM adds browser policies,
Recents navigation and an AIR-specific skin.

The upstream `Makefile` changes the output name to `ezairkernel`. `Ezcard_OP.c`
also casts the byte-sized NOR FAT table to the existing halfword save API,
matching its existing halfword access path and allowing the current GCC
toolchain to compile it. `Ezcard_OP.h` and `NORflash_OP.h` declare existing
functions used by the kernel menu, avoiding implicit declarations. All modified
upstream files carry the required origin/license/modification/date notices.
`source/hzk12.h` is a local
include-case shim for upstream `draw.c`'s lowercase include of tracked
`HZK12.h` on case-sensitive filesystems.

The AIR browser uses DSSMM's OMEGA DE list-stepping policy, adapted to the
AIR ten-row viewport; see `source/launcher_navigation.h`.

The AIR boot image uses Merkin's Mix's OMEGA DE splash by Merkin.
`images/SPLASH.png` is the local copy of `ezfomegade/images/SPLASH.png` from
commit `1c6f015`, whose earlier history remains in DSSMM. The package tests
pin the exact 240×160 BGR555 pixels used by DE firmware.

## Components and notices

- **ChaN** — FatFs R0.16. Its source files retain their own redistribution
  terms and copyright notices.
- **Segger Microcontroller Systeme GmbH** — copyright notices retained in the
  bundled `HZK12.h` font data and `gba_nes_patch.h`; the pinned upstream tree
  gives no separate license for these files. Under the DSSMM import policy,
  these files are treated as GPL-2.0-only; see `COPYING-GPL-2.0`.
- **Unidentified upstream ASCII font data** — `asc126.h` has no separate
  license notice in the pinned snapshot and is treated as GPL-2.0-only under
  the DSSMM import policy; see `COPYING-GPL-2.0`.
- **Jagoomba Color and PocketNES** — emulator payloads embedded in
  `jagoombacolor.h` and `pocketnes.h` as supplied by the pinned upstream
  project. No separate license notice was present in that snapshot; under the
  DSSMM import policy, these files are treated as GPL-2.0-only; see
  `COPYING-GPL-2.0`.
- **EZ-FLASH Team** — AIR kernel and its original card-specific implementation.

The upstream `image.bin`, Windows `Link_kernel_image.exe`, removed
`deair_FW3` firmware blobs, and generated firmware outputs are intentionally
not included. The default local build produces `ezairkernel.gba`. The
`make package` target verifies the pinned upstream `image.bin`, generates
the DSSMM backgrounds and assembles the update using the upstream linker
layout. The skin retains the upstream manual images and file icons.
