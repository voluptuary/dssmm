# Agent quickstart (token-efficient)

This is the compact entry point for agent work in DSSMM. Read `AGENTS.md` for
the charter, then this file. The root `HANDOFF.md`/`PROGRESS.md` and each
project's `HANDOFF.md`/`PROGRESS.md` are **append-only journals**. Never read
them whole; grep their headings and read only the newest entries. Run
`make check-context` for current sizes before planning a long read.

## 1. Read order

1. `AGENTS.md` — mission, ownership, release rules.
2. This file — commands, current state, evidence locations, search hygiene.
3. `HANDOFF.md` §7–§8 only — recent task log and immediate next steps:
   `grep -n '^## ' HANDOFF.md | tail -20`
4. The lane's own `AGENTS.md`.
5. Only the newest journal entries you actually need:
   `grep -n '^## 20' <lane>/PROGRESS.md | tail -20`
   then read that line range.

Skip `docs/history/**` and `*/docs/history/**` unless you are deliberately
investigating history.

## 2. Repository map

| Path | Contents |
| --- | --- |
| `ezfomegade/` | OMEGA Definitive Edition Rev. A/B — stable primary lane |
| `ezfomega/` | Original OMEGA — experimental, hardware-untested |
| `ezfblue/` | OMEGA DE B / BLUE — experimental, hardware-untested |
| `ezfair/` | EZ-FLASH AIR — experimental DSSMM-themed AIR update; local package and linked mGBA SD renderer fixtures; physical testing pending |
| `superfw/` | SuperCard SD/Lite/Chis — independent GPL SuperFW fork |
| `third_party/` | Vendored external repositories used as local build dependencies |
| `docs/` | Current builds, environment, isolation policy, release records |
| `scripts/` | Universal dispatch, policy, packaging and capture tools |
| `tests/` | Isolation/merge/policy fixtures |
| `.github/workflows/` | Read-only CI (never pushes or publishes) |

Root holds only universal material. Develop inside the owning project directory
on its matching branch, then integrate through `dssmm`.

## 3. Build and verify

For a single command that checks the branch, layout, pointer state and one
verifier, use `python3 scripts/agent-flow.py verify <lane>`. For release-equivalent
SuperFW coverage, add `--release`. The helper also standardizes commit, push,
merge and sync; see [`docs/AGENT-WORKFLOW.md`](AGENT-WORKFLOW.md) before using
those commands. Verify only the lane you changed: hosted CI is path-scoped and
skips unchanged kernels. Only shared build inputs schedule all lanes; docs and
CI/policy/test changes do not. `verify-all` is the explicit local full sweep.

```sh
make                                  # help
make ezfomegade                       # build one project
make verify-ezfomegade                # build + full project verifier
make ezfomega   / make verify-ezfomega
make ezfblue    / make verify-ezfblue
make ezfair     / make verify-ezfair
make superfw BOARD=sd|lite|chis        # direct board builds share intermediates
make verify-superfw
make build-all / make verify-all       # explicit full sweep, not routine lane work
make verify-harnesses                  # shared checks + all five verifiers
make check-isolation
make check-doc-pointers                # canonical doc pointers and current state
make check-agent                       # pointer, layout and merge fixtures
make check-context                     # documentation context-cost report
python3 tests/test-project-isolation.py
python3 tests/test-project-merges.py
```

### Verify/build output is log-first

`make <lane>` and `make verify-<lane>` write the full transcript to
`build/<command>-<lane>[-<board>].log` and print only a verdict plus a bounded
tail (last 60 lines on failure, last 6 on success).

- Read the log only when the verdict is `FAIL`.
- Set `DSSMM_VERBOSE=1` (or run under CI, which sets `CI`) to stream the full
  transcript as before.

## 4. Search hygiene

A root `.ignore` excludes junk from ripgrep/fd-style searches:

- archived journals: `docs/history/**`, `*/docs/history/**`
- packaged manager assets: `*/docs/manager/packages/**`
- generated/vendor blobs: `**/source/fw.h`, `**/source/HZK12.h`,
  `**/source/Newest_FW_ver.h`, `**/ff15/ffunicode.c`, `**/*.pack`, `**/*.hex`,
  `**/*.bin`, `**/*.gba`

Use `rg --no-ignore` (or `rg -uu`) only when you deliberately need the archives.

Do **not** open `**/source/fw.h` (≈59,500 lines), `**/source/HZK12.h`,
`**/source/Newest_FW_ver.h`, `**/ff15/ffunicode.c`, or font packs: they are
generated/vendor data, not logic, and a single match can flood context.

## 5. Current state pointers

Verify on GitHub before relying on release state.

| Lane | Checkpoint | Evidence |
| --- | --- | --- |
| DE Rev. A/B | `v8.5.0`, tag `b675fb7`, assets from `4c457320` (2026-12-18) | Stable/latest; fixed carousel press-vs-hold timing (10-frame window, full 5-frame animation); 2026-12-18 plugin roll (Satoru v1.13, GBAmp3 v1.0.9, GBAtxt v1.0.2, Image v1.0.4, NGPGBA v0.6.6, PCEAdvance v7.7.4, S8GBA v1.1.13; Atari 2600 v0.3.18); publication record in `ezfomegade/docs/releases/` |
| Original OMEGA | `v8.5.0-omega`, tag `b675fb7`, assets from `4c457320` (2026-12-18) | `ezfomega/docs/`; fixed carousel press-vs-hold timing (10-frame window, full 5-frame animation); hardware untested |
| BLUE | `v8.5.0-blue`, tag `b675fb7`, assets from `4c457320` (2026-12-18) | `ezfblue/docs/`; fixed carousel press-vs-hold timing (10-frame window, full 5-frame animation); hardware untested |
| AIR | `v8.5.0-air`, tag `b675fb7`, package from `4c457320` (2026-12-18) | `ezfair/`; 2026-12-18 plugin roll (GBAtxt v1.0.2); NGPGBA unbundled; prerelease, hardware untested |
| SuperFW | `v8.5.0-superfw`, Build 2277, assets from `cec602c0`; tag `b675fb7` | `superfw/docs/releases/v8.5.0-superfw.md` and publication record; software-qualified, no board-specific physical qualification |

Historical checkpoints: 8.4.2 `v8.4.2` / `0667532b`, `v8.4.2-omega`, and `v8.4.2-blue`; SuperFW 8.4.3 Build 1096 / `5335137` and 8.4.2 Build 928 / `4093e38`. Hosted CI skips unchanged kernels.

- `docs/current-builds.md` — validated checkpoints and reproduction notes.
- `docs/AGENT-WORKFLOW.md` — fast build/commit/push/merge path and harness first-pass checklist.
- `docs/local-development.md` — container, mGBA/Xvfb, capture tools.
- `harnesses/README.md` and `harnesses/shared-sd.md` — offline repository-wide harness and SD virtualization coverage.
- `docs/isolation.md` — layout, sparse views, merge policy.
- `docs/releases/` and `docs/history/releases/` — canonical notes and archives.
- `HANDOFF.md` §7–§8 — recent milestones and next actions.

## 6. Evidence and journals

- Record results in the owning project's `docs/` JSON/report, not in a giant
  prose entry.
- Journal entries should be short: what changed, how it was verified, the
  exact source commit/build, and a link to the evidence file. Move detail into
  the evidence JSON.
- Never treat a build, mock, emulator run or CI pass as hardware validation.
- Keep the root journals for shared architecture/integration only; routine
  project work updates that project's journals.

## 7. Context budget

Do not cache byte counts in your head or in agent notes. Run
`make check-context` for the current `AGENTS.md`/`HANDOFF.md`/`PROGRESS.md`
cost per set; `python3 scripts/audit-context-cost.py --check` fails when a set
exceeds its budget. Archived history is search-excluded and is not part of the
mandatory reading set.

## 8. Environment gotchas

- No GBA BIOS, ever. Blank mGBA frames are usually configuration, not a render bug.
- mGBA may be `/usr/games/mgba`; headless needs `SDL_AUDIODRIVER=dummy` and `xvfb-run`.
- Direct SuperFW board builds share intermediates: build them sequentially.
  The clean `verify-superfw` path isolates SD/Lite in local worktrees; dirty or
  mismatched trees fall back to sequential builds.
- For the full offline harness and a change-to-check decision guide, see
  [`harnesses/README.md`](../harnesses/README.md). Harness commands use local
  fixtures and vendored sources without downloads; network access is not
  sandboxed from child processes.
- Build numbers derive from full Git history; use a full clone.
- Kernel builds are offline: third-party build inputs, including the Satoru
  core, are vendored under `third_party/`.
- Lost/interrupted logs are not evidence — rerun the check.
- ASan harnesses may need `-fno-pie -no-pie` (already handled where required).
