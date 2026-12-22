# Upstream patches for FluBBa's NGPGBA components

Current as of NGPGBA v0.6.4 downstream (2026-12-18). Linked from
FluBBaOfWard/NGPGBA#6. Each patch applies to its component's pristine
base below (verified by applying all five to fresh checkouts and
building upstream NGPGBA standalone):

- `main.patch` — NGPGBA `32ca6f1`: apply in the repo root
- `TLCS900H.patch` — TLCS900H `1247a66`: apply in the submodule root
- `ARMZ80.patch` — ARMZ80 `920a177`: apply in the submodule root
- `GBA_Shared.patch` — GBA_Shared `1778b1b`: apply in the submodule root
- `NGPFlash.patch` — NGPFlash `be56050`: apply in the submodule root

Contents are fixes to upstream code only (flash/BIOS/SRAM handling,
`encode_r0_pc` fast path, GAS section attributes, timers while halted,
TLCS900H MUL/DIV operand order, bounds checks). Downstream-only work is
excluded (PocketNES menu standardization, personal defaults, flash
overlay/MB layout, DSSMM plugin wiring, crt0 hook, version strings) and
remains in this repository. The flash word-program path and the
HI-chip completion were removed from the patch set (untested: no game
or test ROM exercises them). For licenses see
`THIRD_PARTY_NOTICES.md` in the repository root (NGPGBA entry); the
patch files themselves carry per-file "Modified in this repository"
notices matching the downstream tree.

Save-state bounds ownership (DSSMM vendoring): the chain/length bounds
in `GBA_Shared.patch` are upstream-owned, so a downstream vendor can
drop its local copies of those bounds once this set is applied.
Plugin-mode behavior (launched-ROM state names, plugin state loading,
`usingFlashCart` guards) and the flash-overlay/MB layout stay
downstream-owned here.

