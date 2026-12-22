# A26 vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
branch `main` at commit `75e1f1b5070d0a235f0ca74877944e07a291e5e8`
(2600 GBA v0.3.19; see the dated refresh history below), directory `a26/`: the Atari 2600 emulator for GBA in its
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

Refresh (2026-12-18): current 2600 GBA source pin is
`f45d079168f435d12aa496557f11878904d8d3e2` (release remains v0.3.18).
The audit fixes 6502 status-byte stacking, word alignment for arrays read
as words by the rasterizer, and dirty-mask invalidation after draining
queued register changes. Upstream reports a clean plugin build and a
Flappy-harness capture pixel-identical to its published binary; the exact
PC/clock gate was not rerun.

Refresh (2026-12-18, second): current 2600 GBA pin is v0.3.19 at
`75e1f1b5070d0a235f0ca74877944e07a291e5e8`. It adds timer flag re-arm,
mid-line CTRLPF handling and NMOS PHP B-flag semantics on top of the
earlier audit fixes. The upstream build output is now `prototype.gba`
(the lane build scripts were updated); the DSSMM PogoShell harness layout
is retained and generated outputs are never committed.

Refresh (2026-12-22): 2600 GBA v0.3.20 from pogo.gba `f35af3c7` (also `97eda2d9` mosaic width/comment fix and `2ae4a730` ANC carry). Merged by commit, not version.
