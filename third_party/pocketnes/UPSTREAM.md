# PocketNES vendored source

This directory contains the build inputs from the PocketNES fork snapshot
at commit `9c07f3d1d2a26b957769c5cde942060cc9ea6e64` ("Add MMC5 mirroring
mode for Nametable #3 only"), obtained via the offline source bundle in
voluptuary/pogo.gba (`vendor/offline/sources/pocketnes-9c07f3d....bundle`),
which is Dwedit's PocketNES with the PogoShell plugin argument ABI
(`POGO_FILEHEAD`/`POGO_FILETAIL` at `0x0203FBFC`/`0x0203FBF8`) already
merged:

- `Makefile`, `Makefile_mb`
- `src/` (including the bundled miniLZO 1.07 component, which retains its
  own GPL `COPYING` under `src/minilzo.107/`)

Licensing note: the source tree carries no top-level LICENSE file (the
upstream Dwedit/PocketNES repository likewise has none at its root), so
no license text is asserted here beyond the component notices inside the
tree. DSSMM already ships PocketNES binaries through the upstream AIR
kernel and SuperFW bundles; this import records the exact source the
replacement builds are produced from (verified to build a 144,392-byte
`pocketnes.gba`, matching the pogo.gba control build).

DSSMM does not fetch PocketNES during a build. Kernel lanes that embed a
built-in NES emulator build this tree locally (see each lane's
`scripts/build-pocketnes.sh`) and embed the resulting `pocketnes.gba`;
generated outputs are never committed. Vendor history is a squashed copy
from the pogo.gba offline bundle; this note is the provenance record.
