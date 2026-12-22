# NGPGBA vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `main` at commit `e80820e52603ef6a67a3dc298b413004d72261d9`
(NGPGBA v0.6.4; upstream renumbering after its v0.6.7-v0.6.9 audit series),
directory `ngpgba/`: FluBBa's Neo Geo Pocket emulator with
the pogo.gba second-pass audit fixes (stack/.data overlap, SRAM chain
loss, flash overlay heap allocation, palette table restore, menu-exit
crash fix).

Included:

- `Makefile`, `gba_cart.ld`, `gba_cart.specs`, `gba_mb.ld`,
  `gba_mb.specs`, `patch-crt0.py`, `ngp.header`
- `README.md`, `History.txt`
- `LICENSE-FLUBBA-NOTICE.txt` (component-specific license and attribution
  notice; only GBA_Shared is MIT-licensed)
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

Licensing note: `source/Shared/LICENSE.txt` applies only to GBA_Shared; the
ECL component retains its own `COPYING`. Other FluBBa-authored components
retain all-rights-reserved headers; see `LICENSE-FLUBBA-NOTICE.txt` and the
2026-12-12 author clarification at FluBBaOfWard/NGPGBA#6. Do not describe
the whole emulator as MIT-licensed or distribute it commercially.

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

Refresh (2026-12-18): current source pin is NGPGBA v0.6.6 at
`3dbfd2c87a7772a699693b45688141efff54b70a`. It includes save-state chain
bounds and plugin-mode state loading. `patches/` and `NGPGBA_todo.txt` from
the upstream working tree are not build inputs and are not vendored. The
current FluBBa notice is `LICENSE-FLUBBA-NOTICE.txt`: only GBA_Shared is
MIT-licensed; the other FluBBa components have all-rights-reserved source
headers and are covered only by the author's stated noncommercial repo-use
clarification, not a blanket MIT grant. The ECL library retains its own
`COPYING`; preserve these terms and notices.

Refresh (2026-12-18, second): current source pin is `e80820e`, published
upstream as NGPGBA v0.6.4. After the v0.6.6 import upstream released a
v0.6.7-v0.6.9 audit series, then rebuilt from its verified v0.6.3 base
without the Z80 poll-slice skip and renumbered the result v0.6.4; the
version number is therefore lower than the previously vendored one.
DSSMM's bounded ABI parsing, save-state chain bounds, plugin-mode state
names/loading and flash-overlay adaptations are retained, as are
FluBBa's component notices (only GBA_Shared is MIT).

Refresh (2026-12-22): version strings set to NGPGBA V0.6.0 (pogo.gba `cf106afb`, pinned to upstream). The version went backwards by design; merged by commit. pogo's bounded ABI walk (`1302b7bb`) is already present here in DSSMM-adapted form.
