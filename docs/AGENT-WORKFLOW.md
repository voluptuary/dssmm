# Agent build, test and integration workflow

Use this file for repeatable agent work in the universal devcontainer. It is the
token-efficient companion to `AGENTS.md` and `docs/AGENT-QUICKSTART.md`; it does
not change ownership or release policy.

## 1. Choose the branch before doing work

| Change | Branch | Commit scope |
| --- | --- | --- |
| Universal environment/CI/policy and root-only files | `dssmm` | `root` |
| Cross-tree agent docs and pointer maintenance | `dssmm` | `docs` |
| One hardware kernel and its own docs/evidence | matching lane | that lane |

Start with `python3 scripts/agent-flow.py status`. It prints the branch, local
commit, remote position and dirty paths without dumping Git logs. A hardware
lane may use a sparse checkout, but all tracked projects remain present in Git.
Never hand-delete a hidden project directory.

## 2. Fast path with the workflow helper

`scripts/agent-flow.py` batches the standard checks and refuses unsafe states.
It does not replace verifiers, run hosted CI, publish a release or claim hardware
results.

| Goal | Command | Safety preserved |
| --- | --- | --- |
| Standard checks + one verifier | `python3 scripts/agent-flow.py verify superfw` | Requires the matching clean branch; runs pointer, layout, isolation, merge, pointer fixtures and project checks |
| Release-equivalent SuperFW run | `python3 scripts/agent-flow.py verify superfw --release` | Adds `DSSMM_ARM_IGM=1` so all three board builds include native ARM in-game-menu replay |
| Commit lane work | `python3 scripts/agent-flow.py commit superfw "message"` | Requires branch `superfw`; rejects root or other-project paths |
| Commit universal work | `python3 scripts/agent-flow.py commit root "message"` | Requires branch `dssmm`; rejects project paths |
| Commit cross-tree docs/pointers | `python3 scripts/agent-flow.py commit docs "message"` | Requires branch `dssmm`; allows Markdown, `docs/` and the listed pointer tools/tests only |
| Push current branch | `python3 scripts/agent-flow.py push` | Requires clean tree, zero commits behind, then verifies the remote SHA |
| Integrate a lane | `python3 scripts/agent-flow.py merge superfw` | Requires clean `dssmm`; checks lane scope against the merge base and uses a merge commit |
| Sync after integration | `python3 scripts/agent-flow.py sync superfw` | Requires clean lane and fast-forward only; never resets or force-pushes |
| Docs-only checks | `make check-doc-pointers` / `make check-agent` | Cheap pointer/layout checks without a full kernel build |

`merge` and `sync` do not push unless `--push` is passed explicitly. After a
push, wait for hosted CI to finish and record its run ID; a started run is not a
pass. Integrate through `dssmm`, then sync `dssmm` back to hardware lanes.

### 2.1 Path-scoped CI rule

Hosted CI always runs the cheap shared policy job, then schedules kernel
verifiers from changed inputs. The owner's rule is:

- a change confined to one project's folder selects that project alone,
  including a hardware PR into `dssmm` and a push to that hardware lane;
- docs, CI workflow/policy scripts and tests select no kernel build; shared
  checks still run;
- only shared inputs that can alter kernel build outcomes select all five:
  `Makefile`, `.devcontainer/`, `projects.json` and `scripts/project.py`;
- a mixed change takes the broadest selection above;
- manual `workflow_dispatch` and `make verify-all` are explicit full sweeps.

Changing the selector itself does not change firmware bytes, so it does not
trigger the full sweep it configures. Use the same rule locally:
`make verify-<lane>` for lane work, `make check-agent` for docs/policy work, and
`make verify-all` for shared build inputs or a deliberate release checkpoint.
Never rebuild an unchanged kernel to make a run look more complete, and never
skip a full sweep when a kernel build input actually changed.

## 3. Harness first-pass checklist

Most wasted effort comes from starting a harness with the wrong tree, tool,
fixture or evidence fields. Use this checklist before the first run.

### 3.1 Prepare once

1. Use a full clone in the devcontainer. SuperFW build numbers come from
   `git rev-list --count HEAD`; a shallow clone cannot reproduce a recorded
   number.
2. Confirm the correct branch and clean tree with
   `python3 scripts/agent-flow.py status`. Commit production changes before
   making a candidate image whose displayed number/hash must be reproducible.
3. Confirm tools once: `arm-none-eabi-gcc --version`, `gcc --version`,
   `python3 --version`, and `/usr/games/mgba --version`. Use `MGBA_BIN` if mGBA
   is installed elsewhere. Do not add a BIOS, commercial ROM or emulator state
   to the repository or a release.
4. Run direct SuperFW board builds sequentially because SD/Lite/Chis share
   intermediates. On a clean checkout, `verify-superfw` isolates SD/Lite in
   local Git worktrees while Chis builds in the primary checkout; dirty or
   mismatched trees fall back to sequential builds.

### 3.2 Run the smallest suite that answers the question

- Software regression for one lane: `make verify-<lane>`. Full transcripts are
  in `build/` logs and the command prints only a verdict plus a bounded tail;
  use `DSSMM_VERBOSE=1` only while debugging.
- SuperFW software release gate: `python3 scripts/agent-flow.py verify superfw
  --release`. This includes all three boards, host tests, linked ARM replay,
  native settings/menu mGBA fixtures and `DSSMM_ARM_IGM=1` in-game-menu replay.
- Isolated renderer/artwork preview: run the owning project's native preview
  script (for example `bash superfw/scripts/test-browser-preview-mgba.sh`).
  Use the standard stock SDL mGBA 0.11.0 at `/usr/games/mgba` with
  `SDL_VIDEODRIVER=x11`, dummy audio, and
  `xvfb-run -a -s "-screen 0 1280x1024x24 -noreset"`; serialize concurrent
  `xvfb-run -a` calls with a lane-local `flock` when they share display
  allocation or build outputs. Check the emulator version and expected marker
  pixels; a blank frame is not a pass.
- Native settings/menu fixtures: use separate boots for each scene and verify
  the scene-completion signature before reading screenshots. Rapid key-driven
  scene cycling races repaint. Use `--reference` when comparing against EZ-FLASH
  captures, not when testing real input/persistence.
- Repository-wide offline harness: `python3 harnesses/run.py` (or
  `make verify-harnesses`). It runs shared checks, all five project verifiers,
  and a deterministic ARM compositor microbenchmark, then records logs and a
  run manifest under ignored `build/harnesses/`. It uses no external ROMs,
  images, runner source or network downloads. See `harnesses/README.md` and
  `harnesses/shared-sd.md`.

### 3.3 Capture useful evidence on the first pass

Record these fields with every candidate, before cleaning generated outputs:

- exact command, branch, full source commit, short head, and whether the source
  was dirty;
- tool/emulator versions and any non-default environment variables;
- verifier verdict and full log path in `build/`;
- build number, source fingerprint and firmware hash from
  `superfw/build/<board>/build-info.json` for each SuperFW board;
- capture/marker result and the ignored screenshot or log paths;
- asset sizes and SHA-256 values when a release checkpoint is involved;
- what the run does **not** prove (card timing, power-cycle persistence, SD/Lite
  behavior and NOR writes are not established by mGBA or host fixtures).

Put detail in the owning project's evidence JSON and keep the journal entry
short. If a command is interrupted or its log is lost, rerun it; never turn a
missing log into evidence.

### 3.4 Common first-run problems

| Symptom | Check first |
| --- | --- |
| Blank mGBA frame | Executable path, SDL audio, Xvfb, GBA header/skip-BIOS setting; do not count the run |
| Build number differs | Full clone and exact recorded source commit, not a shallow checkout |
| SuperFW image mismatch | Direct board builds overlap or source bytes differ; use `verify-superfw` or rebuild all three sequentially |
| Settings fail only in native ARM | Confirm `-fno-ipa-ra` and the linked ARM replay, not just host tests |
| Verifier claims missing tool | Rebuild the devcontainer after Dockerfile changes; do not install ad-hoc packages into releases |
| Pointer or evidence JSON missing | Update the owning project's evidence file and rerun `make check-doc-pointers` |

## 4. Pointer maintenance rule

When a document path, canonical heading or current-state pointer moves, update
every reference **and** `docs/pointers.json` in the same change. Run
`make check-doc-pointers` for docs-only edits and `make check-agent` when the
shared layout also changed. CI runs the pointer check; a stale heading, broken
relative link or outdated required current-state phrase fails the branch.
