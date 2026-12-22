# S8GBA vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `main` at commit `9cc8eee9ab196cb41dbb25196ecd879b0015cceb`
(S8GBA v1.1.13; SRAM-state hardening and version footer),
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
record for the import. DSSMM retains menu/card/EEPROM and PogoShell-loader adaptations
documented in this directory; lane `scripts/build-s8gba.sh` builds the
vendored source in a temporary copy with devkitARM (verified 2026-12-09:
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

Refresh (2026-12-18): current S8GBA pin is v1.1.13 at
`9cc8eee9ab196cb41dbb25196ecd879b0015cceb`. It adds SRAM-state-chain
hardening and a version footer. The DSSMM invalid-ROM guard, EEPROM
persistence, menu/card integration and PogoShell loader adaptations are
retained. `S8GBA_todo.txt` is not a build input and is not vendored.
Licensing is component-specific: only GBA_Shared is MIT-licensed; other
FluBBa components retain all-rights-reserved headers and the author
clarification recorded in `../ngpgba/LICENSE-FLUBBA-NOTICE.txt` applies
(not a blanket MIT grant). ECL keeps its own `COPYING`.

Refresh (2026-12-22): S8GBA from pogo.gba `9f308c8c` (bounds-safe machine text and 3D label). Merged by commit, not version.
