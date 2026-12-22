# 2600gba experimental — PocketNES-style hand-written core (side project)

Side project of the shipped `2600gba/` plugin. **Nothing here is built by
the shipped build** (`../build.sh` compiles an explicit source list), and
nothing here may change the shipped tree. Work happens on a copy under
ignored `work/`, produced by `build-and-measure.sh`.

## Goal

Replace the C switch `mainloop` (`../cpu.c`, ~11.8 KB Thumb in IWRAM) with
a hand-written Thumb assembly threaded interpreter in the PocketNES style
(register-resident 6507 state, direct theRom/theRam windows, shared
addressing-mode paths), keeping `decRead`/`decWrite`, the TIA raster, and
all observable timing identical. Success criterion: exact-gate parity
(state/video/capture hashes) **and** materially fewer model cycles than
the C switch on the Flappy TV10→41 gate; otherwise the project is
abandoned and this directory documents why.

## Why this might beat the C switch (and why the 2026-12-06 attempt didn't)

The earlier generator-produced Thumb core (git `95942d0` skeleton, outcome
in `PROGRESS.md`) was correct and progressively optimized, yet its best
configuration was +6.5% slower than the C switch. Identified handicaps to
avoid repeating:

- **Per-instruction full sync** of PC/A/X/Y/SP to memory at the loop head
  (for harness observability). The C compiler elides most stores across
  call-free instructions. This core syncs only before C calls
  (`decRead`/`decWrite`/`do_screen`/`atari_menu`/`exec_slow_op`), at beam
  edges, and on exit — `clk`/`clkcount` handling stays at the exact
  C-equivalent points (see the skeleton comments in `mainloop.s`).
- **Memory-word flags with redundant stores.** Keep that for parity while
  handlers are converted; evaluate a packed NZ byte in a register
  (spilled around calls, like the compiler does) only after handler
  parity is proven group by group.
- **Subroutine addressing tails** measured slower than inline tails in the
  generator attempt; hot modes (imm/zp/abs) are inlined per handler,
  cold modes (izx/izy/abs-indexed page-cross) may call shared routines.

## Layout

- `mainloop.s` — the assembly core (skeleton + converted handlers).
  `exec_slow_op` (in the copied `cpu.c`) executes every opcode without an
  assembly handler yet, including all undocumented opcodes.
- `extract_slow_op.py` — transforms a *copy* of `../cpu.c` into the
  `exec_slow_op` form (switch extracted to ROM, `mainloop` head removed).
  The shipped `../cpu.c` is never edited by the side project.
- `build-and-measure.sh` — copies `../` to `work/pocketcore-src/`
  (excluding this directory), applies the overlay, builds, and runs the
  single-cell exact gate (Normal/Off/scaling-on, Flappy) against
  `work/perf/asm-explore-baseline/results.csv` when present.

## Conversion order (each step: exact-gate parity + cycles, keep or revert)

1. Skeleton (all opcodes via `exec_slow_op`): parity scaffold.
   Measured 127.36 vs 70.41 cyc/guest-clk (+81%); capture/state-start
   identical. This is the plumbing cost every handler must amortize.
2. Implied register ops (transfers, inc/dec regs, flag ops, NOP).
3. Branches.
4. Immediate loads/ALU + accumulator shifts.
5. Zero-page loads/stores/ALU.
6. Absolute loads/stores/ALU (incl. indexed, page-cross).
7. Indirect modes, jumps/calls/returns, stack ops, shifts in memory.
8. Sync-policy tightening (drop head sync; sync at calls/edges only),
   then re-measure. Only if every group stays exact.

## Rules

- The shipped tree (`2600gba/*.c`, `build.sh`, `current/`) stays
  byte-identical; `scripts/build-all-plugins.sh` must keep passing
  against the 0.3.17 EXPECTED hash throughout.
- IWRAM budget: the assembly core lives in `.iwram` (it must, for fetch
  speed); keep an eye on `.data` end vs the 980 B stack headroom of the
  shipped build (`scripts/check-hardware-budgets.py`).
- Findings (numbers + parity per step) go in `../../PROGRESS.md` §1.
  This directory is the project record; `work/` artifacts are regenerable.
