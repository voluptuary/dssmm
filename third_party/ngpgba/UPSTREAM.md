# NGPGBA vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `sdt-opt` at commit `572487a373922e2dba3e220501c82a3aff1c263c`
(ngpgba code tip `bbaa1caafd64879c0d756d7c640a1f99e8bbf704`; supersedes
`main` pin `d0bbdaf4ba5924dcfc168bfb940e2b13375bf433`, NGPGBA v0.6.2),
directory `ngpgba/`: FluBBa's Neo Geo Pocket emulator with
the pogo.gba second-pass audit fixes (stack/.data overlap, SRAM chain
loss, flash overlay heap allocation, palette table restore, menu-exit
crash fix).

Included:

- `Makefile`, `gba_cart.ld`, `gba_cart.specs`, `gba_mb.ld`,
  `gba_mb.specs`, `patch-crt0.py`, `ngp.header`
- `README.md`, `History.txt`
- `LICENSE-FLUBBA-MIT.txt` (refreshed from upstream `3afa421`; the
  third-audit FluBBa MIT correction — sources/build inputs unchanged
  from the pin below)
- `source/` (including `source/Shared/LICENSE.txt` and the ECL
  component's `COPYING` notice)
- `graphics/` (grit inputs)

Excluded as not build inputs: the upstream Builder.html web builder,
Xcode project files, editor workspace files, and logo art.

Update (2026-12-11): `Makefile` refreshed to pogo.gba
`feed8c7` (grit-generated header dependency fix for clean parallel
builds; pinned by the lane build scripts as
`feed8c7b3073663f631d24bec18a0f1dc9b6e8fb`). Serial DSSMM builds
are unchanged by the dependency-only fix.

Licensing note: component license texts inside the tree (notably
`source/Shared/LICENSE.txt`) are authoritative; no separate top-level
license claim is made here beyond those notices.

DSSMM does not fetch NGPGBA during a build. SuperFW builds this tree
locally (`superfw/scripts/build-ngpgba.sh`, in a directory named
`ngpgba` as its Makefile derives the target name from the directory)
and bundles the resulting `ngpgba.gba` as the `NGPG` firmware asset,
replacing the previously pinned NGPGBA v0.5.7 binary blob. The
`RomHeader` ABI (`source/Emubase.h`: identifier `0x1A50474E`, filesize,
flags, bios byte, 32-byte name at offset 24) is unchanged from the blob
build, so the existing SuperFW loader header applies unchanged.
Generated outputs are never committed. Vendor history is a squashed
copy from the pinned upstream tree; this note is the provenance record.

Update (2026-12-14): refreshed to the pogo.gba `ngpgba-v0.6.4` tag
`a8f7bf8acc021fcd5f81937338f1ef5b4e062ae9` (supersedes the
`572487a`/`bbaa1ca` v0.6.3 tree above; the `feed8c7` Makefile is
already byte-identical upstream). The delta is the Z80 poll-slice
skip (`d2e02c5`: `source/ARMZ80/ARMZ80.s`, `source/cpu.s`,
`source/io.s`, `source/Memory.s`) plus the v0.6.4 version strings
(`source/Gui.c`, `source/Shared/EmuMenu.c`, `README.md`); the
sdt-opt second-pass audit fixes are already in both trees. Lane
build scripts pin `a8f7bf8...`. The container build is 124,004
bytes, the same size as the upstream release binary (bytes differ
by toolchain codegen drift).

Refresh (2026-12-17): applied pogo.gba's v0.6.4 release audit at
`964efbb` (refreshed release payload commit `7c84928`). Rebased the
upstream patch set against the v0.6.0 bases and removed untested flash
word/HI paths; the remaining source changes are included in lane
builds. FluBBa's license notices and DSSMM card-specific loader ABI
are preserved.
