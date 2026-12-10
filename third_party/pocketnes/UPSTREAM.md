# PocketNES vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`main` at commit `2269ba1` (full sha in lane build pins), directory
`pocketnes/` (renamed from `PocketNES/` in `05dde13`). The tree
carries the `d0bbdaf` snapshot (including `23a223e` "pocketnes:
adversarial-audit fixes for savestate SRMX, mapper r4 clobbers,
big-CHR setup") plus the third-audit `src/sram.c` bounds fix
`4717f1e` (bounded SRAM chain walks in updatestates/drawstates and
safe compressstate sizing), and `e96da60` "widen WAITCNT probe to
cold reads across the whole cart window; fix load-path bugs" (the
fix for NES games that failed to load). This supersedes the previous
`sdt-opt` pin `572487a373922e2dba3e220501c82a3aff1c263c` (branch
deleted upstream after merging to mainline development). This
supersedes the
previous import from the pogo.gba offline source bundle (Dwedit PocketNES
commit `9c07f3d1d2a26b957769c5cde942060cc9ea6e64`, "Add MMC5 mirroring mode
for Nametable #3 only"), which already carried the PogoShell plugin
argument ABI (`POGO_FILEHEAD`/`POGO_FILETAIL` at
`0x0203FBFC`/`0x0203FBF8`).

Included:

- `Makefile`, `Makefile_mb`
- `README.md`
- `src/` (including the bundled miniLZO 1.07 component, which retains its
  own GPL `COPYING` under `src/minilzo.107/`)

Excluded as not build inputs for DSSMM lanes: upstream `builder.py`, the
`nespack/` Windows packaging tools, and AI-assistant instruction files.
The upstream `Makefile` also enforces its SuperCard WAITCNT rule at build
time (only `src/waitcnt.s` may set WAITCNT, with a cart-capability check);
DSSMM builds consume that guard unchanged.

Licensing note: the source tree carries no top-level LICENSE file (the
upstream Dwedit/PocketNES repository likewise has none at its root), so
no license text is asserted here beyond the component notices inside the
tree. DSSMM already ships PocketNES binaries through the upstream AIR
kernel and SuperFW bundles; this import records the exact source the
replacement builds are produced from (verified 2026-12-08 to build a
179,824-byte `pocketnes.gba` with the documented devkitARM toolchain,
versus 144,392 bytes for the original offline-bundle snapshot).

DSSMM does not fetch PocketNES during a build. Kernel lanes that embed a
built-in NES emulator build this tree locally (see each lane's
`scripts/build-pocketnes.sh`) and embed the resulting `pocketnes.gba`;
generated outputs are never committed. Vendor history is a squashed copy
from the upstream tree at the pinned commit; this note is the provenance
record for the import.
