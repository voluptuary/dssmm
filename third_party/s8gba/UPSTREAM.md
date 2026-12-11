# S8GBA vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `sdt-opt` at commit `572487a373922e2dba3e220501c82a3aff1c263c`
(s8gba code tip `104f14bf53135718f9dc6fcb1f6cfc80ed17b9b6`, "remove
broken Accurate mode and Renderer toggle"; supersedes pin `947545f`),
directory `s8gba/`. That tree is the
PogoShell/DSSMM conversion (commit `08318af`) of FluBBa's
S8GBA (upstream `FluBBaOfWard/S8GBA` at `ef82d70`, imported
into pogo.gba by history-preserving subtree merge `367ce1d`),
a SEGA 8-bit emulator for GBA supporting SG-1000/SC-3000/
Mark III/Master System/Game Gear/Othello Multivision/Coleco.
Some systems require user-supplied BIOS files to run games;
the plugin itself loads and menus without them.

Vendored: `Makefile`, `gba_cart.ld`, `gba_cart.specs`,
`patch-crt0.py`, `source/` (including `source/Shared/`
with its MIT `LICENSE.txt` and ECL `COPYING`), `README.md`,
`ADAPTATION.md`, `History.txt`. The Xcode project, Builder
HTML, logo, and generated outputs are not vendored.
Vendor history is a squashed copy (the pogo.gba repository
history is the upstream record); this note is the provenance
record for the import. DSSMM does not modify the vendored
source; lane `scripts/build-s8gba.sh` builds it in a
temporary copy with devkitARM (verified 2026-12-09:
`main` build 90,880 bytes, LZ77 (`--vram e`) 54,044 bytes)
and `patch-crt0.py` preserves the PogoShell ABI block.

Update (2026-12-11): `Makefile` refreshed to pogo.gba
`feed8c7` (grit-generated header dependency fix for clean parallel
builds; pinned by the lane build scripts as
`feed8c7b3073663f631d24bec18a0f1dc9b6e8fb`). Serial DSSMM builds
are unchanged by the dependency-only fix.

Licensing: MIT per `source/Shared/LICENSE.txt` (FluBBa
shared code); the ECL component carries its own `COPYING`.
Retain both license files with any redistribution.
