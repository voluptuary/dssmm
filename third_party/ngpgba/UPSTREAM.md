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
