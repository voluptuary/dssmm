# Satoru vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `main` at commit `e2ca54eb34504cbb997afb8cf3bc4010ee69b44e`
(Merkin’s Mix Satoru v2.0), directory `satoru/`:

- `Makefile`
- `src/`
- `LICENSE` (GNU GPL v2)
- `PERMISSIONS.md`
- `src/minilzo.107/COPYING` (GPL v2 or later, Markus F. X. J. Oberhumer)

The current copy has no DSSMM-local edits. That tree is Merkin's Mix of Excalica's Satoru v2.0 (upstream credits
to FluBBa, Dwedit, and others are in the pogo.gba release notes and
`LICENSES/THIRD_PARTY_NOTICES.md` at the pinned pogo.gba commit). It supersedes
the previous direct Excalica vendoring (commit
`5dc935226636a009af70a1350a05e32f67a52cfe`): the DSSMM menu/loader
adaptations that used to live in per-lane `scripts/satoru-dssmm.patch`
files are already merged in this tree, so lanes now build it unpatched
with `VARIANT=ezflash` (EZ-Flash family: DE/Original OMEGA/BLUE/AIR) or
`VARIANT=supercard` (SuperCard family, defines `SLOW_ROM_CART=1`).

Local modification (2026-12-08, DSSMM): `src/ui.c` and `src/sram.c` guard
their remaining unguarded `rtc` uses with `#if RTCSUPPORT`. Upstream
still fails to link with `RTCSUPPORT 0` (undefined `rtc` from
the clock menu and config save/restore). The guards do not change the
default (`RTCSUPPORT 1`) output for either variant. Each modified file
carries a dated header comment per repository policy. This supersedes the
previous v0.99-rc1 import (commit `92bfc8e`); rc3 also drops
`src/fontpal.bin` upstream (DATA2 is now `designs.bin` only). Verified
2026-12-08 builds: `ezflash` 167,988 bytes and `supercard` 167,688
bytes with the documented devkitARM toolchain.

Update (2026-12-09): refreshed to pogo.gba `main` `4e24e7f` (upstream
merge `0cf8c9b`). The refreshed `src/ui.c` carries upstream
`#if RTCSUPPORT` guards at two of the three former DSSMM sites and
the lane builds now link RTCSUPPORT=0 without local source edits, so
no DSSMM modification is carried in this import. Verified 2026-12-09
builds: `ezflash` 172,424 bytes (LZ77 109,712) and `supercard`
172,124 bytes (LZ77 109,432) with the documented devkitARM toolchain.

Update (2026-12-11): refreshed `src/` to pogo.gba `v1.02`
(tag commit `714a9d05ca6745fbd0e129c10096b987931604a5`, upstream
Satoru v1.02 subtree merge). The DSSMM-custom `%_mb.elf` Makefile
target and `src/gba_mb_my.ld`/`gba_mb_my.specs` are retained.
Verified 2026-12-11 builds: `ezflash` 172,684 bytes and
`supercard` 172,384 bytes with the documented devkitARM toolchain
(same sizes as the upstream v1.02 release binaries).

DSSMM does not fetch Satoru during a build. Each kernel lane's
`scripts/build-satoru.sh` copies this tree to a temporary directory and
builds the requested variant locally with devkitARM. Generated `.elf`,
`.gba` and build directories are never committed. Vendor history is a
squashed copy (the pogo.gba repository history is the upstream record);
this note is the provenance record for the import.

Refresh (2026-12-15): rolled to pogo.gba `765dca5` (Satoru
v1.11 subtree merge `b885a54` of upstream Satoru v1.11
`0cd2693`; supersedes the v1.02 pin `714a9d0...`). The
2026-12-08 local `RTCSUPPORT` guards in `src/ui.c`/`src/sram.c`
are dropped: upstream v1.11 carries its own guards in `ui.c`
and rewrote `sram.c` RTC handling; lane builds use the default
`RTCSUPPORT 1` and both variants link. Container builds:
ezflash 184,648 bytes, supercard 184,348 bytes. The `%_mb.elf`
multiboot link rule was removed upstream (multiboot removed in
v1.11); lane builds use `VARIANT=ezflash|supercard` as before.

Refresh (2026-12-15, second): rolled to pogo.gba `6d9b3f1`
(Satoru v1.12 subtree merge `baa7d31`; supersedes the v1.11 pin
`765dca5...`). Changes are upstream-only: single-ROM preview
guard (`sram_preview_leave` only when more than one ROM is
present) and the fullscreen early-line scroll-write fix
(`fullscreen.s` FF42/FF43 early writes drawn on that line).
No DSSMM modifications are carried. The upstream-removed
`src/speedhacks_old._s` leftover was dropped from the vendored
tree. Container builds: ezflash 184,856 bytes, supercard
184,556 bytes.

Refresh (2026-12-17): rolled to Satoru v1.13, pogo.gba merge
`2cc6fe036902419b2a50195670ed7bf65a27632d` (release commit
`a3396d8`). The upstream game-specific tile/OAM hold fixes are included;
the menu/loader adaptation remains the established `ezflash`/
`supercard` build variants. Both variants are rebuilt locally with
devkitARM; the raw attached release images are not used in kernels.

Refresh (2026-12-18): current upstream pin is
`d361a2ed10c9246cdb11cf8f3ea36efbd091cdf2`. The vendored runtime remains
Satoru v1.13; the pin records the upstream-facing patch series that keeps
the bounded PogoShell ROM-name walk, NUL advance, and terminated basename
copy when future Satoru imports are made. The reference patch files are
not firmware build inputs and are omitted from this curated vendor tree;
the checked source contains the applied fix.

Refresh (2026-12-22): Satoru from pogo.gba `f134835a` (upstream v1.20 subtree merge `d8512d12`, regenerated Merkin's Mix patches `960e2bd0`, savestate loader fixes, menu markers). Three-way merged with our adapted tree as base/ours/theirs; our RTCSUPPORT guards survived. Merged by commit, not version.

Refresh (2026-12-29): the current pin `e2ca54eb34504cbb997afb8cf3bc4010ee69b44e`
includes pogo.gba's removal of redundant art and its optional no-cheat build.
DSSMM uses the default cheat-enabled `ezflash` and `supercard` variants.
SuperCard SD/Lite are pinned separately to v1.20 under `third_party/satoru-v1.20`.
