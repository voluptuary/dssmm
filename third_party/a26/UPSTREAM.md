# A26 vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `sdt-opt` at commit `572487a373922e2dba3e220501c82a3aff1c263c`
(a26 code tip `118cb95ec008407bbf8daf74c083f048fbc81e16`, v0.3.15;
supersedes `main` pin `d0bbdaf4ba5924dcfc168bfb940e2b13375bf433`,
release v0.3.14), directory `a26/`: the Atari 2600 emulator for GBA in its
PogoShell plugin form (standard argument block at `0x0203FBF8`, ROM
appended after the plugin image with the layout from
`pogo_harness_layout.c`).

Included: the full `a26/` source tree as upstream (`build.sh`,
sources, `COPYING`, `CREDITS`, `readme.txt`).

Licensing note: the tree's `COPYING` text is authoritative for the
emulator sources; the pogo.gba plugin harness glue follows the
repository's plugin terms. No separate top-level license claim is made
here beyond those notices.

DSSMM does not fetch A26 during a build. SuperFW builds this tree
locally (`superfw/scripts/build-a26.sh`, driving the upstream
`build.sh` in a scratch copy) and bundles the resulting `a26.gba` as
the `A260` firmware asset for `.a26` files. Generated outputs are
never committed. Vendor history is a squashed copy from the pinned
upstream tree; this note is the provenance record.

Update (2026-12-15): refreshed to 2600 GBA v0.3.16
(`6857c14`): Controls/Display/About menus aligned with
GBAvid/GBAmp3 standardized styling. The upstream build
output moved from candidate/ to current/, and the lane
build scripts were updated to match. No DSSMM modifications
were present in this tree (it was byte-identical to upstream
2600gba before this roll).

Update (2026-12-15, second): refreshed to 2600 GBA v0.3.17
(`d446739`, tree `9817f07`): PocketNES-style kernel exit for
EZ-Flash in `ui.c`. Upstream-only change; no DSSMM
modifications.

Update (2026-12-16): refreshed to 2600 GBA v0.3.18
(`f8f6451`, tree `a6e0974`): value-gated mask-dirty compose
skip in `memory.c`. Upstream-only change; no DSSMM
modifications. The upstream `experimental/` ASM-core
side-project directory is not vendored (not part of the
release build).

Refresh (2026-12-17): incorporated the upstream correctness audit at
`b3a1c086ef5aa84865db62a21bf09e54c50ce782`: ctype calls now receive
unsigned characters, and the rasterizer's first-pixel invariant is
initialized explicitly. The release plugin remains v0.3.18.
