# Satoru vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) at `main` commit `3afa42193804be30d2451f8dc179f2174a5a47c7`
(post-v0.99-rc3; includes the third-audit `src/sram.c` fix `5ac91cb`
on top of release v0.99-rc3, `eb84e4f`), directory `satoru/`:

- `Makefile`
- `src/`
- `LICENSE` (GNU GPL v2)

That tree is Merkin's Mix of Excalica's Satoru v0.99-rc1 (upstream credits
to FluBBa, Dwedit, and others are in the pogo.gba release notes and
`LICENSES/THIRD_PARTY_NOTICES.md` in the v0.99-rc1 download). It supersedes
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

DSSMM does not fetch Satoru during a build. Each kernel lane's
`scripts/build-satoru.sh` copies this tree to a temporary directory and
builds the requested variant locally with devkitARM. Generated `.elf`,
`.gba` and build directories are never committed. Vendor history is a
squashed copy (the pogo.gba repository history is the upstream record);
this note is the provenance record for the import.
