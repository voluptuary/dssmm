# ezfomegade — current working architecture

Always work in the most token-efficient manner possible: reuse existing findings and validation evidence, read only relevant context, batch independent checks, and avoid duplicate work or unnecessary output. Preserve correctness, required testing, and clear continuation notes.

Target: EZ-FLASH OMEGA Definitive Edition Rev. A/B. Repository: voluptuary/dssmm.
Read root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this directory's
compact `HANDOFF.md`; use `PROGRESS.md` for recent entries. Pre-compaction
journals are archived under `docs/history/journal-pre-compaction-2026-11-26/`.

All five branches (`dssmm`, `ezfomegade`, `ezfomega`, `ezfblue`, `superfw`) track the same combined tree with four isolated project directories. This hardware branch is a
development lane for ezfomegade/, optionally shown through worktree-local sparse
checkout. Other project directories remain tracked even when hidden. Never
commit their removal. Kernel source/assets/tests/protocols stay private here.

On branch ezfomegade, edit only this directory and update THIS AGENTS/HANDOFF/
PROGRESS as needed. Root journals are for shared architecture/integration only.
Merge ezfomegade normally into dssmm, then merge dssmm back to synchronize.
Do not directly merge a different hardware lane; integrate through dssmm.
Universal root changes belong on dssmm or a shared feature branch.

From the Git root, run make ezfomegade and make verify-ezfomegade. A sparse view
can be set with git sparse-checkout set --cone .devcontainer .github docs scripts
tests ezfomegade; disable sparse checkout for the full combined view. See root
docs/isolation.md for complete commands, CI policy and validation limits.

Previous agent instructions and exact branch journals are preserved under
docs/history/pre-shared-tree/; earlier single-project tracked-tree, frozen
snapshot and blanket merge prohibitions are historical, superseded by this
architecture. Current project HANDOFF/PROGRESS preserve their complete history.

Preserve hardware-specific flash/save/reset protocols, all credits and logs.
Source/build/host checks do not qualify physical hardware. The current 8.4.2
normal releases use source `0667532b`: DE is stable/latest; OMEGA and BLUE are
hardware-untested. New MiGoomba integration needs hardware testing.
Do not recreate candidates, replace releases or upload manual source ZIPs for
repository maintenance. Never claim arbitrary future same-file changes cannot
conflict; test merges and builds relevant to the actual change.

## MiGoomba integration

GB/GBC payload is MiGoomba v0.1 at4b401e2, variant ezode.
See docs/plugins/MIGOOMBA.md and docs/plugins/migoomba.json for exact source/digests, variant
limitations and reproduction. Do not edit the generated migoomba.h manually or
reuse another card's variant. Run the focused payload/loader test and full
project verifier for changes; preserve64KiB .esv handling and cache bounds.
Do not claim old save-state compatibility or hardware qualification from mocks.
DSSMM 8.4.2 includes MiGoomba; earlier releases retain their previous emulator.

2026-11-29 current stable: v8.4.2, source `0667532b`, includes the alias-free/clipped-name SD-launch fix and MiGoomba. Full local/source/native mGBA checks passed; no affected physical-card confirmation claimed. Preserve card-specific hardware protocols and release evidence under docs/releases/.
