# PocketNES vendored source + release binary

2026-12-10 roll (supersedes the `2269ba1` pin below): the source
tree (`Makefile`, `Makefile_mb`, `README.md`, `src/`) is updated to
pogo.gba `main` commit
`2a0874015501acb90008296fb21b568bd4c63dc1` ("adopt rebuild tree":
Dwedit + GamingFanboy ports, menu standardization, CHR-RAM
rendering fixes `256fecd`, hardware load-wedge fixes `c562aab`/
`84064e9`, multiboot embed dropped, build number 9.99), with
`set_fast_waitstates()` call disabled in `src/main.c` (the
hardware-validated probe-disabled candidate). The shipped bytes
are the upstream release binary `nes.gba` (100,928 bytes, sha256
`6ee9fbdf2f934ae66aa9a7803451f7515dcabb30f1b4c6291c42cca646beb502`)
from the `pocketnes-v9.99` release asset
`pocketnes-v9.99.zip` (sha256
`9de1143c0200e7d15af1282519c15eb19bed88e071d5217f20b07691a437c14b`,
replaced in place under the same tag on 2026-12-10; `LICENSES/`
from that zip is vendored alongside). Lane `build-pocketnes.sh`
scripts now verify + stage this pinned binary instead of building
from source: an offline rebuild from this tree with this
container's devkitARM produces a different-layout binary
(sha256 `b8744472…`, toolchain codegen drift), while the release
bytes are the hardware-validated candidate. The source tree is
retained for provenance and future rebuilds.

Superseded pin (history): This directory previously contained the
build inputs from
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
built-in NES emulator stage the vendored release binary `nes.gba`
(see each lane's `scripts/build-pocketnes.sh`, which verifies its
sha256 and copies it to the payload input); the source tree above is
retained as the provenance/rebuild input for that binary. Vendor
history is a squashed copy from the upstream tree at the pinned
commit; this note is the provenance record for the import.
