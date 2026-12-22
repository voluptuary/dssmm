# Plugin roll 2026-12-22 - continuation

Source: pogo.gba HEAD `c7dd99ef` (cloned at /home/linux/work/pogo.gba).
Merge by COMMIT, not version: upstream-pinned plugins may show lower versions.

## Completed and swept (all five lane verifiers)
- gbatxt: pogo `aea47502` (+`d0a91c06`), v1.0.3 - commit `aa779c35`.
- a26 (pogo `2600gba/`): pogo `f35af3c7` (+`97eda2d9`,`2ae4a730`),
  v0.3.20 - commit `6fdbd6b0`.
- s8gba: pogo `9f308c8c` - commit `6fdbd6b0`.
- ngpgba: version strings V0.6.0 (pogo `cf106afb`); the bounded ABI walk
  (`1302b7bb`) is already present in DSSMM-adapted form - commit `806984a7`.

## No payload change
- image: pogo `e70da07a` is its fuzz test harness and README only.

## Pending
- pocketnes (our pin `2a087401`): 5 commits through `ed5c27fa`. Diff:
  config.h version 9.99->9.98 (upstream pin), loadcart.c big-CHR setup,
  map211.s jy_chr* globals, new_speed_hack.c bytecmp pointer advance,
  savestate2.c MAPR block (mapper-211 CHR registers), sram.c scaling/gamma
  clamps. The five smaller files were merged and reverted unverified; the
  savestate2 block still needs a careful merge.
- satoru: DONE - three-way merged pogo `f134835a` (upstream v1.20 subtree
  `d8512d12`, regenerated patches `960e2bd0`, savestate fixes, menu markers)
  with our adapted tree; RTCSUPPORT guards survived.

## Unchanged at the pins
gbamp3, gbavid, pceadvance (pogo policy keeps PCEAdvance at v7.7).

## Lite bundle change
Satoru v1.20 no longer fits SuperCard Lite's 496 KiB image (image was 2,560
bytes over even at 512 KiB). The Atari 2600 core is no longer bundled on
Lite; every other emulator and the Help UI remain. Lite build PASS.

## Final: drop-in adoption (2026-12-22)

pogo.gba closed all 11 vendoring issues and published the drop-in contract
(docs/provenance/dssmm-vendoring.md): a roll is a copy, never a merge.
Every plugin directory was re-vendored from pogo `fcb4d15c` (LF, no
DSSMM-only edits inside the trees). Two generated release payloads that
pogo no longer tracks (`nes.gba`, `pce.gba`) moved to third_party/payloads
with their pinned hashes, and the ten lane build scripts stage them from
there. The DE/OMEGA/BLUE boot-engine default is now Fast (FPGA).
Five-lane sweep: DE, OMEGA, BLUE, AIR PASS; SuperFW chis/sd/lite PASS.
