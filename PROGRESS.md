# DSSMM progress log

## 2026-12-26 — Ordered cross-lane functional suites and DE timing

- Added ordered shared manifests and a behavior matrix for the EZ family, AIR,
  and SuperFW, with renderer/card differences and open coverage gaps explicit.
- Removed redundant GUI-only host tests; OMEGA has no `launcher_navigation.h`
  and now runs production-backed wrap-scope and repeat checks, BLUE has a
  behavioral `/SYSTEM` lookup test and code-size guard, and AIR has local
  equivalents for 25 supported behaviors (eight unsupported by design).
  SuperFW's new SYSTEM wrap-scope assertion passes in its ordered suite.
- Added DE `test-nor-format-host.sh` (production format cancel, confirm,
  progress, erase/persist failure and catalog clearing), `test-nor-write-art-host.sh`
  (transparent-sentinel staging), and file-start attribution headers to modified
  DE/OMEGA/BLUE `draw.c`.
- On dirty integrated worktree based on `90afc3f22e66`, all five lane verifiers
  pass: DE 136s (47 host scripts/108s), OMEGA 105s (42/77s), BLUE 115s
  (36 suites), AIR 199s (25/80s + 27 mGBA cases), SuperFW 546s; `make check-agent`
  passes. Reworked DE's NOR pipeline fixture from 121s of default write+delete
  replays to a 28s default production write replay; delete's production
  erase/progress and shared artwork remain covered by focused host tests.
  Optional full write+delete replay passed in 51s. Software evidence only.

## 2026-12-26 — mGBA 0.11.0 pin, Xvfb hardening and full verification

- Pinned the SHA-verified upstream 0.11.0 source build in `.devcontainer` and
  kernel CI. A separate no-cache image built from the updated Dockerfile reports
  `/usr/games/mgba 0.11.0`. mGBA launch/capture paths force SDL X11 and Xvfb
  `-noreset`; window discovery stays bounded and shared DE/OMEGA/BLUE displays
  are serialized.
- On the dirty integrated worktree at HEAD `90afc3f22e66`, `make verify-all`
  passed DE (195s), OMEGA (66s), BLUE (100s), AIR (200s) and SuperFW (510s).
  Standalone SuperFW background/browser/native-visual/NOR/Start fixtures and
  optional pinned Atari diagnostic/runtime checks passed. Recorder metadata was
  then made version-dynamic; 0.11.0/0.10.1-formatted version probes, a fresh
  30-frame capture and the 10-check Atari menu fixture passed. `make check-agent`,
  workflow YAML parsing and `git diff --check` passed afterward.
- Fixed the OMEGA test wrapper to use extant production-backed checks while
  preserving the deleted generic helper fixture. The hardware-budget lint now
  ignores deleted working-tree paths but continues checking present tracked
  harnesses. Old 0.10.1 capture provenance remains unchanged; no hardware
  qualification is implied.

## 2026-12-24 — Integrated verification

- `make verify-all` passed all five lanes at `e0541158`; six branches synchronized; none pruned. Software only.

## 2026-12-16 — Repair stale shared policy assertions

- Hosted policy job `49921738187` failed because the hardware-budget test
  searched for the old `PAYLOAD_LIMIT` name in `pogo_plugin.c`; the loader
  correctly uses `POGO_PAYLOAD_LIMIT`, declared in `pogo_plugin.h`. Reproduced
  on the unchanged `dssmm` baseline, then updated the assertion to check both
  the 14 MiB definition and its loader use. The shared PogoShell fixture also
  expected built-in NES/SMS/PCE handlers despite seeded `/SYSTEM/PLUG`
  overrides; its expectations now match the documented plugin-first contract.
  Its SuperFW harness also needed the header declaring the extracted resolver's
  `pogo_plugin_candidate_path` dependency. `make check-agent` and the shared
  64 MiB FAT32/PogoShell harness pass. The root correction changes tests and
  fixtures only. Separately, SuperFW commit `8011044b` aligns the selected-file
  argument to the shared 47-byte ABI; focused SD/Lite/Chis tests and the full
  verifier pass (531s), with no GBAvid/GBAmp3 source or asset changes.
- Continuation: commit/push the root-only test correction and confirm hosted CI
  before integrating the verified AIR lane.

## 2026-12-03 — Adversarial offline harness audit

- Hardened runner evidence/timeouts/process cleanup and the shared FAT32/
  PogoShell fixture (bounds, safe mapping, ASan/UBSan). Added runner/context
  tests, AIR header validation, and offline guidance; removed the duplicate DE
  IWRAM test and corrected current lane counts.
- Refreshed SuperFW baseline to `7fe32b7`; snapshots pass for all five lanes
  (341/336/352/42/234 inputs).
- Clean `make verify-harnesses` pass at `2eb4cf6`: shared 42s, five verifiers
  1,624s, ARM benchmark 0.668s. Evidence:
  `build/harnesses/20261203T145450Z-60760/run.json`. Later `mkfs.vfat` probe
  fix passed `make check-agent`; `make check-context` passed. Software-only.
- Hosted checks passed at `a485814` on all six branches: runs
  `47139195329`, `47139200610`, `47139204994`, `47139212766`, `47139218952`,
  `47139225053`.

## 2026-12-03 — Complete hosted AIR integration checks

- Hosted full-kernel workflows passed at `bc45081` on all six branches:
  dssmm `47124623101`, DE `47124655368`, OMEGA `47124666433`, BLUE
  `47124678924`, SuperFW `47124719681`, and AIR `47124730896`.
- The final documentation-only commit `b945888` passed hosted checks on all
  six branches: dssmm `47124879627`, DE `47124899669`, OMEGA `47124908915`,
  BLUE `47124922166`, SuperFW `47124934094`, and AIR `47124943402`. All six
  remote branches were verified at that commit.

## 2026-12-03 — Establish experimental EZ-FLASH AIR lane

- Added `ezfair/` from EZ-FLASH AIR upstream commit
  `ceab997cce40f87d99e03dd807818520c577b00a`, preserving the Apache-2.0
  license and documenting component attribution. The starting point builds
  only `ezairkernel.gba`; it is not yet a DSSMM menu port or a complete
  cartridge update image. No hardware qualification is claimed.
- Local `make verify-all` passed for DE, OMEGA, BLUE, AIR and SuperFW at source
  commit `263910e` with only a pending `ezfair/CREDITS.md` documentation edit.
  The AIR verifier passed in 8 seconds. `make check-agent`,
  `make check-isolation`, project isolation/merge tests and
  `make check-doc-pointers` also passed. No AIR kernel inputs changed.
- `scripts/check-snapshots.py` still reports the pre-existing SuperFW
  `Makefile` baseline mismatch; the AIR baseline check matched 42 inputs at
  `4c58a35`. The unrelated SuperFW baseline was not changed.
- Integrated into `dssmm` at `edfd903`, added the lane verification record at
  `5a02959`, then synchronized `dssmm` to `ezfomegade`, `ezfomega`, `ezfblue`,
  `superfw` and `ezfair` at `bc45081`. Hosted checks for this shared commit
  are running.

## 2026-12-02 — Refresh kernel-input baselines at verified checkpoint

- Updated all four `projects.json` baselines to `9fe9c41`, the source commit
  for successful hosted full-kernel sweep `46943160760`. It records the
  existing `git init` step in the isolated Satoru build wrapper that was newer
  than the prior baseline.
- `python3 scripts/check-snapshots.py` now passes: DE 341, OMEGA 336, BLUE 352
  and SuperFW 234 kernel inputs unchanged from the verified checkpoint.
  Project isolation and merge tests also pass; no kernel inputs changed.

## 2026-12-02 — Offline parallel SuperFW verification

- The clean SuperFW verifier now builds SD and Lite in isolated local Git
  worktrees while Chis uses the primary checkout. Dirty/mismatched sources or
  missing `flock` use the sequential fallback; the final image-set identity
  check runs before native mGBA tests.
- Satoru's vendored upstream files remain unchanged. The wrapper applies the
  DSSMM patch in external temporary storage without a nested Git repository or
  global EOL workaround. A forced no-cache core build reproduced the existing
  Satoru payload hash; the offline GB/GBC mGBA runtime fixtures passed.
- `python3 scripts/agent-flow.py verify superfw` passed in 1,064s at
  `55da649`; Build 1048 images passed identity/integrity checks at SD 523,776,
  Lite 505,344 and Chis 1,880,576 bytes. The earlier serial run was 1,259s.
  Logs: `build/verify-superfw.log` and
  `superfw/build/verify-superfw-*-parallel.log`. Hosted run `46929409813`
  passed at `4ebf37e`; the lane merged normally at `9a08bf9`.
- Verification is offline and proves software paths only; Build 1048 is not a
  hardware-test package and no hardware qualification is implied.

## 2026-12-02 — Cross-kernel shared card and PogoShell ABI

- Added `harnesses/fixtures/shared-card.json` and
  `harnesses/test-shared-pogoshell.py`. The offline test generates one 64 MiB
  FAT32 card fixture and passes its sectors through each kernel's own FatFs,
  production plugin resolver and PogoShell argument builder. It checks common
  plugin paths, lookup priority and ABI vectors without importing third-party
  binaries. The built-in GB/GBC runner remains the explicit lane-specific
  exception; hardware card protocols are not shared.
- `make verify-harnesses` passed all four local kernel verifiers and the ARM
  compositor benchmark. Its run manifest is
  `build/harnesses/20261202T123929Z-49680/run.json` (run began at
  `575cd54d`, with a dirty tree; shared checks were rerun against the final
  test code). `make check-agent` passed on the final tree and a clean worktree
  at `43ff83a`.
- Hosted checks for `43ff83a` passed on all five branches: dssmm
  `46888861988`, DE `46888886165`, OMEGA `46888887230`, BLUE `46888886960`,
  and SuperFW `46888886617`. The change is synchronized across all four
  hardware branches.
- This establishes host-side FAT32/FatFs, lookup and launch-ABI compatibility,
  not execution of arbitrary plugins or physical SD-card qualification.

## 2026-12-02 — Repository-wide offline harnesses

- Added root `harnesses/README.md`, `shared-sd.md`, and `run.py`; `make
  verify-harnesses` now runs `make check-agent`, `make verify-all`, then the
  fixed SuperFW ARM artwork-compositor workload. It captures the full source
  commit, dirty-tree state, selected tool versions, exact commands, durations,
  exit codes and per-step logs under ignored `build/harnesses/`.
- A clean-worktree run at source commit
  `93267adbf3700280dcb742d94d97fa4edad079ca` passed with
  `working_tree_dirty=false` and no pre-existing build outputs: `check-agent`
  2.952s, all four lane verifiers 1,913.465s, benchmark 0.598s. Lane results:
  DE 283s, OMEGA 212s, BLUE 217s, SuperFW 1,200s (three boards built
  sequentially). The run manifest is
  `build/harnesses/20261202T064101Z-55498/run.json` in that clean worktree.
- Headless screenshot assertions passed, including the SuperFW themed load
  popup captures. SuperFW's linked ARM/FatFs save/reload fixture passed with 45
  virtual SD writes. The compositor benchmark passed one synthetic case at
  65,668 ARM instructions and 328-byte stack high-water; these are not physical
  GBA cycles. No hardware result is claimed.
- Comparison: Pogo's six-profile C-model/mGBA runner requires an external mGBA
  source checkout and prepared raw SD image. The supported path now relies on
  DSSMM's lane-owned offline fixtures; the old script is a compatibility
  wrapper and rejects its retired external-image arguments. Satoru `gbtest`
  ideas retained are deterministic workloads, explicit pass conditions,
  framebuffer/guard assertions, and repeatable instruction profiling; no
  external ROM suite was copied.
- `docs/pointers.json`, quickstart/workflow references and the root project
  policy now include the root harness paths. `make check-agent` and
  `make check-context` passed. Hosted all-kernel run `46826463091` passed.
- The clean-worktree replay confirmed the harness starts from repository
  contents alone with the standard devcontainer toolchain; no external ROM,
  raw SD image, runner source or network download was needed.
- Integration: commit `f0ed8a9` was fast-forwarded to `ezfomegade`, `ezfomega`,
  `ezfblue` and `superfw`. Hosted lane runs `46831125888`, `46831134955`,
  `46831144560` and `46831153616` all passed.

## 2026-12-01 — Corrected Satoru assets for all four 8.4.3 releases

- Replaced all six firmware assets in place from `9a13ea123c7fa0a5c424e5c703803e5332125ab0`. The release tags still identify the original `dcc53bc` checkpoint; SuperFW replacements retain Build 989.
- All four local verifiers and GitHub Actions run `46552851928` passed. The staged EZ images matched the local verification outputs; all three staged SuperFW images passed boot resource, memory-layout and package checks. Downloaded firmware and folder art matched staged bytes; the DE release remained latest. Physical GBC retest is pending.

Purpose: a running record of milestones, dead ends, failed attempts, fixes,
workarounds, staged work and possible future tactics. Newest first. This is the
condensed root log; detailed per-project evidence lives in each project's
`docs/`, release JSON and git history.

The full root logs before the 2026-11-26 restructure are archived verbatim in
[`docs/history/root-journals-2026-11-26/`](docs/history/root-journals-2026-11-26/).
Earlier pre-shared-tree branch journals for the three EZ-FLASH lanes are under
their own `docs/history/pre-shared-tree/` directories; SuperFW's earlier journal
is under `superfw/docs/history/journal-pre-compaction-2026-11-26/`.

## 2026-11-30 — Offline kernel builds and deduplicated verifier work

- **Offline:** Excalica Satoru (GPL-2.0) pinned upstream
  `5dc935226636a009af70a1350a05e32f67a52cfe` is now vendored under
  `third_party/satoru` (`Makefile`, `src/`, `LICENSE`, upstream bytes preserved
  via `.gitattributes` `third_party/** -text`, provenance in `UPSTREAM.md`).
  `scripts/build-satoru.sh` in all four projects copies that tree, applies
  `satoru-dssmm.patch` and builds locally; **no build path fetches from the
  network**. No other build step uses `git fetch`/`curl`/`wget`/`pip`. (Devcontainer
  provisioning still needs network; that is environment setup, not the repo build.)
- **Caching:** identical Satoru core outputs are cached under a content hash of
  script + patch + vendored source + variant; `DSSMM_SATORU_NO_CACHE=1` forces
  rebuild. Offline builds of all four variants (`ezode`, `ezo`, generic,
  `superchis`) reproduced previously verified payload bytes exactly
  (135,572 / 135,436 / 135,444 / 135,444 bytes, matching SHA-256).
- **Redundant tests removed:** `superfw/scripts/verify.sh` previously called
  `scripts/build.sh` once per board, and `build.sh` ran the full linked ARM
  replay suite each time (artwork-compositor, native-settings, native-plugins
  GBA/GBC/PCE, carousel, ingame-package), repeating common-code checks 3× and
  repeating a full `make clean` rebuild per board. Now `build.sh` accepts
  `DSSMM_BUILD_TESTS=full|board` (default `full`, unchanged standalone); verify
  runs the expensive shared replays once (on Chis) and board-specific checks
  (boot resources, carousel memory, board package) on SD/Lite. Board sequencing
  and `make clean` are retained. **Measured `make verify-superfw`: rc=0** on this
  checkpoint; shared `check-doc-pointers` + `check-isolation` + policy tests
  ~1–2 s. `scripts/project.py` prints per-lane elapsed seconds; `make -j4
  verify-all` can run independent lanes in parallel (SuperFW boards stay
  sequential).
- **CI scope:** `third_party/` is universal; `third_party/**` is a shared build
  input that schedules all four kernels; sparse-checkout examples updated to
  include `third_party`. `UNIVERSAL`/policy tests updated.
- Docs: `CREDITS.md` corrected (Satoru now; MiGoomba historical);
  `docs/plugins/SATORU.md` notes vendored source; `docs/AGENT-QUICKSTART.md`
  notes offline builds. No firmware source change; no release.

## 2026-11-30 — Selector limited to kernel build inputs

- Owner clarified that changing CI policy/workflow/tests cannot change one byte
  of firmware, so those changes must not rebuild kernels. `select_ci_targets`
  now schedules all four kernels only for shared build inputs: `Makefile`,
  `.devcontainer/`, `projects.json` and `scripts/project.py`. Docs, CI
  workflow/policy scripts and tests run shared checks with `kernel` skipped.
  Changing the selector itself is therefore a no-kernel event.
- The rule is recorded in `AGENTS.md`, `docs/AGENT-QUICKSTART.md`,
  `docs/AGENT-WORKFLOW.md` §2.1 and `docs/isolation.md`; focused tests cover
  build-input, policy, docs, one-lane, mixed, hardware PR and manual cases.
- Local `git diff --check`, `python3 tests/test-project-isolation.py`,
  `make check-agent` and `make check-context` passed. Hosted `46327599831`
  passed `policy`, `select` and `no-kernel` with `kernel` skipped, confirming
  the selector change itself rebuilds no kernel. Focused selection results:
  lane `["superfw"]`, policy `[]`, docs `[]`, build `all four`, mixed lane+docs
  `["superfw"]`. No firmware source, build input or release asset changed.

## 2026-11-30 — Path-scoped CI hardware sync

- Intermediate broad-draft rule synced from `dssmm` to all hardware lanes at
  `0bd083c`. Hosted `46325947439` (BLUE), `46325954553` (DE), `46325960059`
  (OMEGA) and `46325966068` (SuperFW) passed all four kernel jobs, but that
  rule was overbroad because no firmware input changed. These runs are
  historical evidence, not the final trigger rule.
- The later docs-only evidence sync at `ce28568` skipped `kernel` on `dssmm`
  (`46327097281`) and all four hardware lanes (`46327187195`, `46327194186`,
  `46327201536`, `46327208371`). All branches/remotes matched and worktrees
  were clean. No physical qualification or release state changed.

## 2026-11-29 — Path-scoped verification rule

- Owner feedback identified that a one-lane SuperFW change should not rebuild
  and validate all four kernels. CI now derives kernel targets from paths
  changed since the push/PR base. A path under `superfw/` schedules only
  SuperFW; a `dssmm` merge of that lane therefore runs one verifier, not four.
- `.github/workflows/kernel.yml` separates an always-on `policy` job (shared
  isolation, merge, pointer and policy fixtures) from `select`, `no-kernel` and
  `kernel` jobs. `scripts/project_policy.py` gained `select_ci_targets`,
  `ci_targets_for_event` and a `--ci-targets` output mode.
- Final rule: project-folder-only changes select that kernel; docs/CI-policy/test
  changes select none; shared build inputs select all four; manual
  `workflow_dispatch` and `make verify-all` are explicit full sweeps.
- Hosted `46323870347` revealed that GitHub marks a run failed when every
  matrix entry is absent; an explicit `no-kernel` job replaced the empty
  matrix. Draft runs `46324074722`, `46324306792`, `46324699262` and the four
  hardware syncs above are historical selector evidence, superseded by the
  build-input-only rule. Simulating the preceding SuperFW merge
  (`6e1092a..612de76`) through `--ci-targets` returns only `superfw`. No
  firmware source, build input or release asset changed.

## 2026-11-29 — Agent workflow and documentation pointers

- Added `scripts/agent-flow.py` with compact status, standard verification,
  scoped commit, fast-forward push, merge and sync commands. It refuses dirty
  trees, wrong branches, off-target paths and behind-remote pushes; it never
  replaces a verifier, runs hosted CI, publishes a release or claims hardware
  behavior.
- Added `docs/AGENT-WORKFLOW.md` with the first-pass harness checklist: full
  clone, exact branch/commit, tool versions, smallest sufficient suite,
  evidence fields, common blank-frame/build-number failures and the boundary
  between emulator/ARM evidence and physical qualification.
- Added `docs/pointers.json`, `scripts/check-doc-pointers.py` and focused tests.
  The check validates canonical files/headings, all tracked Markdown links and
  fragments, path-like pointers in agent entrypoints, required current-state
  phrases and forbidden stale "current" claims. It is wired into `make
  check-agent` and hosted kernel CI.
- Refreshed stale current-state text in the quickstart, isolation/local/harness
  docs, release index, root journals and all four project charters. The current
  checkpoint remains DE/OMEGA/BLUE 8.4.2 at `0667532b` and SuperFW in-place
  Build 928 at `4093e38`; only earlier Build 822 has owner Chis observations.
- Local `git diff --check`, `make check-agent` and `make check-context` passed.
  No firmware source, build input or release artifact changed, so expensive
  firmware suites were not rerun.
- Hosted run `46291819132` failed the pointer preflight on all four lanes: the
  checker accepted `superfw/build/` only because that ignored output directory
  exists in this worktree. Added `superfw/build/` to the generated-path
  allowlist so a fresh checkout behaves identically. Hosted runs `46292049648`
  (`8fb9813`) and `46293117670` (`e72c9a2`) passed all four isolated lanes. All
  hardware lanes were fast-forward synced and pushed to `e72c9a2`; hosted runs
  `46294155433` (BLUE), `46294165105` (DE), `46294174918` (OMEGA) and
  `46294185702` (SuperFW) passed. No firmware input or published artifact
  changed. Next: continue the SuperFW parity and EZ-FLASH roadmap.

## 2026-11-29 — SuperFW 8.4.2 in-place correction

- Integrated Build 928 fixes through `superfw` → `dssmm` and back-synced the
  hardware lane. Start clock selection corners now match the 19px top bar bottom,
  and Interface accent choices Dark/Steel persist after reload.
- Local `make verify-superfw` at source `4093e38` and hosted isolated-kernel run
  `46274275362` passed. The owner-authorized in-place replacement moved
  `v8.4.2-superfw` to that source, replaced all four assets, appended two New
  fixes bullets to the existing notes, and preserved DE as `/releases/latest`.
- All downloaded assets matched local bytes. Evidence:
  `superfw/docs/build-928-validation.json` and
  `superfw/docs/releases/v8.4.2-superfw-publication.json`. No physical card
  result is inferred; only earlier Build 822 has owner Chis observations.

## 2026-11-29 — Four normal 8.4.2 releases and native artwork previews

- Integrated the card-specific preview fixture improvements and refreshed the
  README GIFs with fictional landscape Title art, distinct NES/Game Boy Box
  proportions, and the transparent release-pack `R` folder. The gradient square
  placeholders no longer appear in any README GIF.
- `make verify-all` at source `0667532b` exited 0 for all four projects; SuperFW
  SD/Lite/Chis Build 911 images passed the sequential board gates and native/mGBA
  checks. Hosted isolated kernel run `46266218456`, snapshots, folder-art and
  isolation/merge checks passed. No physical card result is inferred.
- Published `v8.4.2`, `v8.4.2-omega`, `v8.4.2-blue` and `v8.4.2-superfw` as
  normal releases at the same source. All ten downloaded assets matched the
  staged bytes; GitHub `/releases/latest` resolves to DE `v8.4.2`. Older stable
  releases and the owner-tested SuperFW Build 822 remain available.
- A new full GitHub clone at `v8.4.2` built all six kernel variants without
  private inputs or previous outputs. DE, OMEGA, sealed BLUE and all three
  SuperFW images matched their published downloads byte for byte.
- Archived superseded OMEGA/BLUE Test 5 prerelease bodies and asset metadata
  before their page removal. Their git tags remain historical records.

## 2026-11-26 — Agent token-efficiency quickstart

- Added `docs/AGENT-QUICKSTART.md` (read order, commands, current-state and
  evidence pointers, search hygiene), a root `.ignore` excluding archived
  journals and generated/vendor blobs from searches, log-first
  `make build-*`/`verify-*` output under `build/`, and `make check-context` to
  report documentation context cost.
- No firmware, build input, release artifact or historical journal changed.
  This is a universal root/docs/tooling change on `dssmm`.

## 2026-11-26 — SuperFW Build 822 published

- Rebuilt all three boards from `2f73b53b`; sd/lite/chis hashes match
  `superfw/docs/build-822-validation.json` exactly. Published the normal release
  `superfw-build822` with the three `.fw` images and full `folder-art.zip`.
- Notes follow the Build 769 cumulative catalog with the 822 cartridge icons,
  DE-aligned settings rows, PCE return fix and external Atari status. Body
  matches the canonical file; all four downloaded assets are byte-identical.
- `--latest=false` again failed to preserve `/latest`: 822 became latest. DE
  `v8.4.1` was restored with REST `make_latest=true` and the endpoint verified.
  Build 827 remains an unpublished local software checkpoint.
- Evidence: `superfw/docs/releases/superfw-build822-publication.json`.

## 2026-11-26 — Root journal restructure

- Split the three overgrown root files by purpose: `AGENTS.md` (charter,
  architecture, release policy, roadmap), `HANDOFF.md` (cold-start rebuild and
  recent task state) and this milestone log. Removed duplicated release/CI
  narratives and stale per-checkpoint entries while preserving the full originals
  in `docs/history/root-journals-2026-11-26/`.
- No firmware, build, test or release content changed. Documentation-only
  change; no kernel tests were rerun.

## 2026-11-24/25 — SuperFW Build 822/827, RAM workspace, Atari externalized

- Build 822 (source `2f73b53b`) passed full all-3 board, native ARM, host, mGBA
  and IGM checks plus source/integration CI; recorded in
  `hardware-test/superfw/build822/build822.json`. It was the owner's current
  Chis hardware-test image. Owner reported on Chis: Boots, Atari games load and
  Exit works, PCE
  games load and (later) PCE Exit works; PCE icon remains generic. Exact plugin
  revision was not stated.
- Main EWRAM was nearly full (Build 822: 256,648 of 257,024 bytes). Build 827
  (`db4e640`) added `menu_workspace.c/.h`, a strictly leased union of the 9,600 B
  selected-art hot copy and 8,192 B settings snapshot. Settings parsing/commit/
  readback/rollback hold an explicit lease; generation invalidates stale art.
  Five SDRAM artwork slots, 8,192 B settings capacity and the 16 KiB stack floor
  remain. Development Chis link recovered about 8,144 B (248,504 B EWRAM used);
  all-3 host/FAT16/FAT32, ARM cart-bus, linked save/reload and simultaneous
  native save/art checks passed.
- The first local full verifier stopped on a new workspace test's fixed 5 s
  marker. The failure was retained, focused reruns passed, and the fixture was
  changed to bounded completion polling with a distinct pending color. Kernel
  inputs and bytes were unchanged by that fixture fix.
- Atari 2600 plugin development moved to <https://github.com/voluptuary/a26.gba>.
  The owner upload is preserved only as provenance metadata in project history;
  the obsolete root/project ZIP was removed with owner authorization because it
  failed the isolation gate. No Atari engine changes remain in DSSMM.
- Public SuperFW is still Build 769. The superfw lane is ahead of `dssmm` until
  the normal integration/sync; do not publish 822/827 by accident.

## 2026-11-24 — EZ-FLASH SD-launch corrective releases

- Published DE `v8.4.1` (`a948b936`, stable/latest), Original OMEGA
  `v8.4.1-omega-test5` (`29bbb055`) and BLUE `v8.4.1-blue-test5` (`9bc24e0`,
  firmware still reports 8.4.2). Each passed its full local/source and all-4 CI.
- Reproduced and fixed with real native mGBA launch fixtures: DE/BLUE optional
  SD alias handling and Original OMEGA clipped-name handling. Card save,
  transfer and reset protocols were untouched.
- All six downloaded assets matched, including `folder-art.zip`. BLUE kept its
  sealed stock-size, firmware-free image and official-FPGA-update requirement.
  No affected-card physical confirmation; OMEGA/BLUE remain untested.
- Prior OMEGA/BLUE prerelease pages were removed only after exact archive and
  replacement download verification; tags retained. Archive:
  `docs/history/releases/prerelease-retention-sd-launch-2026-11-24.json`.
  DE latest endpoint was explicitly re-verified.

## 2026-11-24 — README showcases, canonical name, fork reproducibility

- Current project name is "DS Style Merkin's Mix"; historical journals and
  release bodies remain records of their time. BLUE's published relabel is
  `v8.4.1-blue-test5`; same source/assets.
- Root README gained four real native menu GIFs plus original fictional cover/
  title art under `docs/media/game-art/` with prompts/provenance. Capture uses
  stock SDL mGBA 0.10.1, private Xvfb/XDG_CONFIG_HOME, xdotool and Pillow 9.4;
  no BIOS, emulator patch or new kernel driver. Captures are visual references,
  not hardware/timing proof.
- A fresh fork must reproduce the complete build/test state: the devcontainer
  feature lock is committed, all six board builds and checkpoint reproduction are
  documented in `docs/current-builds.md`, and the current SuperFW source was
  integrated through a normal hardware PR. Build numbers need full history.

## 2026-11-23 — SuperFW Builds 759/769 and BLUE launch audit

- SuperFW `superfw-build759` (`67b20b57`) and `superfw-build769` (`37c9e06`)
  were published as normal releases after all-3 local/native ARM/mGBA and all-4
  integration CI passed, with all downloaded assets and full `folder-art.zip`
  matching. Only prior Chis physical observations qualify hardware; PCE and
  SD/Lite remained open.
- BLUE SD audit fixed alias-free exFAT rejection with a permanent five-case
  native mGBA launch fixture. No BLUE release or physical claim.
- Release lesson: `--latest=false` on creation did **not** preserve GitHub's
  `/latest`; the build briefly became latest. It was restored by an explicit
  REST `make_latest: true` on the DE release and re-verified. Always query the
  endpoint after publishing.
- Owner later confirmed PCE games load on Chis 769 but Exit restarted the game
  and the PCE icon was generic; the current release note/README were corrected
  and the prior body archived. Firmware/assets/tags unchanged.

## 2026-11-17/18 — SuperFW Build 667; settings crash corrected

- Build 640/Test 6 hard-froze when changing Interface settings, so the owner
  withdrew it. The tag and publication evidence are retained; the build must
  never be recreated or retagged. Public downloads were temporarily unavailable.
- Root cause: GCC 16.1.0 ARM Thumb-1 IPA register allocation let a callee clobber
  a register its caller treated as preserved, specifically on the settings path.
  SuperFW now disables IPA-RA locally; no other kernel's compiler flags or
  hardware protocols changed.
- The fix used settings save-on-exit with cooperative verified steps, independent
  header color and aligned clocks. A permanent native linked-ARM fixture
  (source/generator/runner/docs tracked on the default branch) reproduces the
  class of fault that host-only tests missed.
- Build 667 (`a7259a83`) was published as a normal release after all-3 native/
  IGM/ARM/mGBA and all-4 CI passed. Only Chis has owner hardware observations;
  new timing/gameplay and SD/Lite remain unqualified. GG/SMS Exit, PCE and full
  DE parity remained open.

## 2026-11-16 — SuperFW Test 5, Build 624, DMA replay

- Test 5 (`a4cafca`, Build 624) published with Chis/SD/Lite images and full
  `folder-art.zip`; all local/native/IGM/ARM and integration CI passed. Test 4's
  page/assets were archived then removed; its tag retained.
- Added optional pixel-exact SuperFW DMA replay using stock SDL mGBA 0.10.1,
  Xvfb and the shared standard-library PNG reader: 12 Light/Dark background
  frames, every 38,400 pixel checked plus framebuffer guards. No emulator patch,
  new dependency or private BIOS. Fixture cycle counters are not physical FPS.
- Test 6/Build 640 followed, then was withdrawn for the settings freeze above.

## 2026-11-14 — SuperFW Test 4 and prerelease retention policy

- Test 4 (`19429735`, Build 531) published for all three boards. Title mode
  checks original EZ-FLASH GBA game-code artwork after filename matching; Box
  mode remains DSSCC filename-matched. All hosted/local/package/download checks
  passed; no hardware validation claimed.
- Owner set the retention policy: keep one public prerelease page per SuperFW,
  BLUE and Original OMEGA lane; archive superseded bodies/asset metadata under
  `docs/history/releases/` before removal; retain tags; never prune stable DE.
- Added the standard mGBA preview environment (stock 0.10.1 at
  `/usr/games/mgba`, Xvfb/xdotool, dummy audio) and corrected the packaged
  preview. Chis artwork/boot observations do not qualify plugin timings.

## 2026-11-13 — SuperFW Test 2/Test 3

- Test 2 (`c748fea`) published for Chis/SD/Lite, then superseded. Test 3 followed
  the cross-variant port work. Artwork/settings and SYSTEM save behavior were not
  hardware-validated at that stage.

## 2026-11-12 — SuperFW lane, MiGoomba 8.4.0, release-note unification

- SuperFW bootstrapped as the fourth isolated project from upstream
  `dabbf49`, with its own GPL notices, tests, assets and `sd`/`lite`/`chis`
  variants. A first clean-checkout CI failure (six upstream emulator payloads
  omitted by ignore rules) was fixed by tracking those exact assets and adding a
  narrow ignore exception.
- MiGoomba v0.1 (`4b401e2`) was embedded per platform (`ezode` for DE, `ezo` for
  Original, `generic` for BLUE to avoid unverified DE rumble writes). Generated
  headers are committed, so normal builds need no upstream download.
- Published 8.4.0: DE stable/latest, Original OMEGA Test 4 and BLUE Test 3
  prereleases. All local verifiers, save/conversion/legacy replays, focused
  Cppcheck, packaging, asset downloads and hosted CI passed. No new physical or
  old-save compatibility claim.
- Unified all 19 release bodies to the four ordered sections (about 43% shorter),
  preserving model warnings, credits and historical limits. Original bodies and
  metadata were archived before editing.
- BLUE Test 4 followed the FrankieT19 comparison: stock-size firmware-free
  sealed image, DDR state loading, pending-save/NOR/map/patch/settings
  safeguards, and persistent NOR RTS combinations explicitly blocked until a
  compatible validated runtime exists. Physical validation remains outstanding.
- Codespaces-to-local migration: documented one-clone/one-container recovery in
  `docs/local-development.md`. Lost `/tmp` logs and process handles were treated
  as unverified and rerun locally.

## 2026-11-11/12 — Shared-tree compartmentalization

- Replaced the old per-branch layouts with one identical combined tracked tree on
  all branches. Hardware branches became development lanes; worktree-local sparse
  checkout hides unrelated projects without deleting them from Git.
- Preserved all pre-conversion journals under each project's
  `docs/history/pre-shared-tree/`. A one-time ancestry bridge recorded the old
  already-imported hardware heads without rewriting history; future merges use
  ordinary Git.
- Added CI changed-path scope checks, reverse `dssmm`→lane sync support, sparse-
  aware layout/build selection, a live `projects.json` registry and real-Git
  isolation/merge fixtures.
- Corrected layout misunderstandings: projects are direct root children (no
  `targets/` wrapper); `dssmm` contains all four; hardware lanes use the same
  matching directory plus universal root.
- Verified all builds, sparse verifiers, merge rehearsals, release-byte
  comparisons (DE needed an explicit `GAME_TITLE` to reproduce its published
  header) and the user-facing READMEs.

## 2026-10-16 → 2026-11-10 — Adversarial audit and 8.x hardening

Condensed from the archived root logs; detailed private evidence is in the
EZ-FLASH projects' `docs/` and historical release records.

- NOR work: F-022 status/error propagation, IWRAM relocation, full readback and
  device-protocol comparison; S71 metadata IRQ/VBlank hazards corrected.
- Loader work: PSRAM load policy bounded reads, exact-read/close handling,
  chunk planning, 8 MiB ROM and legacy 4 MiB plugin window handling, abort before
  patch/boot. No further code-level defect was found; physical selector behavior
  stayed unverified.
- Memory work: RAM/stack/cache audits, heap bounds, cache invalidation and layout
  guards; EWRAM/IWRAM margins recorded. Static bounds never qualified runtime
  stack peaks.
- Save/settings work: transactional replacement, long-LFN backup path, CP936
  encoding, marked-art correction, save-path rotation and manual-import
  compatibility.
- ROM-size audit: lossless NOR asset packing enabled the 8.3.1 refresh; refreshed
  releases were downloaded and verified.
- Releases from 7.4.x through 8.3.2 were published; DE's published hash needed
  an explicit `GAME_TITLE` because `gbafix` otherwise derived the header title
  from the checkout directory name.
- Dead ends/lessons: a 2 MiB-capped candidate produced owner-reported white
  screens; save-popup artwork alignment remained unresolved on hardware; GitHub
  default-branch rename attempts returned 403 until the owner acted; ASan host
  runs looped under PIE until harness binaries were rebuilt with
  `-fno-pie -no-pie`.

## Staged items and future tactics

- SuperFW Build 928 (source `4093e38`) includes the shared workspace, 19px top
  bar/Steel colors, corrected clock corners and persisted accents; Build 911 at
  `0667532b` is the historical checkpoint. Recover further RAM only with
  explicit ownership/lease rules; never move byte-parsed settings into cartridge
  SDRAM or shrink settings/stack budgets.
- SuperFW parity still open: PCE icon/return polish, GG/SMS/plugin Exit paths,
  settings persistence/layout, NOR carousel edges, SD/Lite behavior.
- Optional SuperFW card-bus mGBA harness improvements exist in review notes; they
  are a future testing extension, not a replacement for native mocks or physical
  qualification. Do not combine them with EZ drivers.
- Atari 2600 plugin work belongs in `pogo.gba`; DSSMM keeps only provenance.
- EZ-FLASH: pursue BLUE updater/FPGA verification and Original OMEGA hardware
  coverage when the owner can test. Keep save/transfer/reset protocols separate.
- Release engineering: always verify `/releases/latest`, archive before pruning,
  and check downloaded assets against local bytes.
- Reproducibility: use full clones and recorded source commits for build numbers;
  rerun any interrupted check rather than trusting a missing log.
