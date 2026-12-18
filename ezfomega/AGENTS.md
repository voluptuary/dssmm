# ezfomega — current working architecture

Always work in the most token-efficient manner possible: reuse existing findings and validation evidence, read only relevant context, batch independent checks, and avoid duplicate work or unnecessary output. Preserve correctness, required testing, and clear continuation notes.

Target: EZ-FLASH OMEGA (original). Repository: voluptuary/dssmm.
Read root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this directory's
compact `HANDOFF.md`; use `PROGRESS.md` for recent entries. Pre-compaction
journals are archived under `docs/history/journal-pre-compaction-2026-11-26/`.

All six branches (`dssmm`, `ezfomegade`, `ezfomega`, `ezfblue`, `ezfair`,
`superfw`) track the same combined tree with five isolated project directories. This hardware branch is a
development lane for ezfomega/, optionally shown through worktree-local sparse
checkout. Other project directories remain tracked even when hidden. Never
commit their removal. Kernel source/assets/tests/protocols stay private here.

On branch ezfomega, edit only this directory and update THIS AGENTS/HANDOFF/
PROGRESS as needed. Root journals are for shared architecture/integration only.
Merge ezfomega normally into dssmm, then merge dssmm back to synchronize.
Do not directly merge a different hardware lane; integrate through dssmm.
Universal root changes belong on dssmm or a shared feature branch.

From the Git root, run make ezfomega and make verify-ezfomega. A sparse view
can be set with git sparse-checkout set --cone .devcontainer .github docs scripts
tests third_party ezfomega; disable sparse checkout for the full combined view. See root
docs/isolation.md for complete commands, CI policy and validation limits.

Previous agent instructions and exact branch journals are preserved under
docs/history/pre-shared-tree/; earlier single-project tracked-tree, frozen
snapshot and blanket merge prohibitions are historical, superseded by this
architecture. Current project HANDOFF/PROGRESS preserve their complete history.

Preserve hardware-specific flash/save/reset protocols, all credits and logs.
Source/build/host checks do not qualify physical hardware. The historical 8.4.2
normal releases use source `0667532b`; current 8.4.3 releases use `dcc53bc`.
DE is stable/latest; OMEGA and BLUE are hardware-untested. AIR remains an
upstream baseline without a DSSMM port. New MiGoomba integration needs
hardware testing.
Do not recreate candidates, replace releases or upload manual source ZIPs for
repository maintenance. Never claim arbitrary future same-file changes cannot
conflict; test merges and builds relevant to the actual change.

## Satoru integration

The development GB/GBC payload uses the Satoru `ezo` build.
See `docs/plugins/SATORU.md` for the source pin, controls and launch policy.
Run the linked payload/loader test and project verifier after changing the
core. Preserve 64KiB `.esv` handling and keep SWI 11h for EWRAM distinct
from SWI 12h for the halfword bus. Published 8.4.2 used MiGoomba v0.1; 8.4.3 uses Satoru;
see `docs/plugins/MIGOOMBA.md`.

## Image viewer integration

The development kernel embeds the pogo.gba JPG/BMP/GIF/PNG viewer as
built-in plugin type 9 for `.jpg/.jpeg/.png/.gif/.bmp` files.
See `docs/plugins/IMAGE.md` for the source pin, launch policy and
the `icon_IMG` system icon. Run the linked payload test and project
verifier after changing the core.

Current normal release: v8.5.0-omega tag remains at `b675fb7` (8.4.2 `v8.4.2-omega` / `0667532b` is historical); firmware asset refreshed in place from `3da55d69` on 2026-12-18. It includes the 2026-12-18 plugin roll (Satoru v1.13, GBAmp3 v1.0.9, GBAtxt v1.0.2, Image v1.0.4, NGPGBA v0.6.6, PCEAdvance v7.7.4, S8GBA v1.1.13; Atari 2600 v0.3.18), and fixed carousel press-vs-hold timing (10-frame window, one step per full 5-frame animation). Full lane verifier and hosted kernel checks passed; physical hardware remains untested. Evidence under docs/releases/. Keep Original OMEGA drivers and hardware limits isolated.
