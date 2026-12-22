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
- satoru (our pin `d361a2ed`): 6 commits through `f134835a`, including
  `d8512d12` upstream Satoru v1.20 subtree merge and
  `960e2bd0` regenerated Merkin's Mix patches.

## Unchanged at the pins
gbamp3, gbavid, pceadvance (pogo policy keeps PCEAdvance at v7.7).
