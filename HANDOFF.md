# DSSMM cold-start handoff

Purpose: cold-start setup and current continuation. Read root `AGENTS.md` and
`docs/AGENT-QUICKSTART.md`; for active work, read only §§7–8 here and the owning
project's `AGENTS.md` plus newest journal headings.

## 1. What this repository is

DSSMM is one shared tree with five independent firmware lanes:

| Directory | Hardware | Installable output |
| --- | --- | --- |
| `ezfomegade/` | EZ-FLASH OMEGA Definitive Edition Rev. A/B | `ezkernelnew.bin` |
| `ezfomega/` | Original EZ-FLASH OMEGA | `ezkernel.bin` |
| `ezfblue/` | Newer EZ-FLASH OMEGA DE B / BLUE | `ezbluekernel.bin` |
| `ezfair/` | EZ-FLASH AIR experimental upstream port | `build-package/ezairkernel.bin` |
| `superfw/` | SuperCard SD / Lite / SuperChis | `build/<board>/superfw.fw` |

The three OMEGA-family kernels are not interchangeable. SuperFW is a separate
GPL project; all branches track the same tree. Verify current releases and
qualification in [`docs/current-builds.md`](docs/current-builds.md).

## 2. Rebuild from zero

### 2.1 Prerequisites
Use Git, Docker and VS Code with Dev Containers (plus WSL on Windows). Keep the
clone in the Linux filesystem. The container path needs no host toolchain; see
[`docs/local-development.md`](docs/local-development.md) for platform setup.

### 2.2 Clone

```sh
mkdir -p ~/src && cd ~/src
git clone https://github.com/voluptuary/dssmm.git
cd dssmm
code .
```

Use a **full clone**: SuperFW build numbers depend on complete Git history.
Run **Dev Containers: Reopen in Container** and wait for the pinned image/features
to build. Tool versions and environment are documented in
[`docs/local-development.md`](docs/local-development.md).

### 2.3 If the devcontainer is corrupt or will not start

Try these in order; never delete the repository or its volumes:

1. Check `git status --short .devcontainer`; rebuild the container in VS Code,
   then try **Rebuild Container Without Cache**.
2. If its record is broken, inspect `docker ps -a` and the exact container's
   labels/mounts before removing only that container. Do not remove volumes or
   unrelated containers.
3. Check Docker with `docker version` and `docker run --rm hello-world`.
   Restart Docker Desktop/WSL on Windows or the daemon on Ubuntu. If disk or
   pulls fail, inspect `docker system df` and recover space carefully.
4. Keep `.devcontainer/devcontainer-lock.json` pinned; rebuild online if feature
   downloads fail. For the native Ubuntu fallback, install:
   ```sh
   sudo apt-get update
   sudo apt-get install -y build-essential git gh make cmake cppcheck lcov \
     python3 python3-pil python3-unicorn python3-yaml python3-setuptools nodejs \
     zlib1g-dev libssl-dev libsdl2-dev libpng-dev curl xvfb xauth xdotool
   sudo bash .devcontainer/install-mgba.sh
   sudo dkp-pacman -S gba-dev
   export DEVKITPRO=/opt/devkitpro
   export DEVKITARM=$DEVKITPRO/devkitARM
   export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
   ```
   (Install `devkitpro-pacman` first; see its official setup guide.) Verify
   `arm-none-eabi-gcc --version`. Keep this handoff and
   `docs/local-development.md` aligned with container changes. Never add BIOS
   files to the image, repository or releases.

### 2.4 Recover ignored/local assets after a workspace loss

Tracked sources, fixtures and release artwork return with a clone. Before
release, check folder art with
`python3 scripts/prepare-folder-art.py release-assets/folder-art.zip --check`;
never substitute generated art. Rebuild ignored `hardware-test/` images from
their recorded source. `/tmp` worktrees/logs and generated binaries are
disposable, not evidence. Keep private BIOS files outside the checkout and
remove them after local tests.

## 3. Verify the checkout

From the repository root inside the container, run shared checks and the
affected lane's verifier:

```sh
git status --short --branch
make check-isolation
python3 tests/test-project-isolation.py
python3 tests/test-project-merges.py
python3 scripts/agent-flow.py verify <lane>
```

Use `make verify-all` only for an explicit full sweep; on a full checkout it
selects all five projects. `make verify-superfw` covers the board variants.
Direct SuperFW board builds share intermediates and must be sequential; the
clean verifier isolates SD/Lite and builds Chis in the checkout. See the
quickstart and `docs/AGENT-WORKFLOW.md` for lane checks and previews.

## 4. Branch and worktree workflow

Branches are `dssmm`, `ezfomegade`, `ezfomega`, `ezfblue`, `ezfair` and
`superfw`; all track the same tree. Work only in the matching lane. Integration
and sparse-checkout details are in `docs/isolation.md` and
`docs/AGENT-WORKFLOW.md`. AIR's package is software evidence, not hardware
qualification. Do not rely on temporary worktrees or absolute `/tmp` paths.

## 5. Where the evidence lives

- `docs/current-builds.md`, `docs/releases/` — current checkpoints, notes and
  publication records.
- `docs/local-development.md`, `docs/isolation.md` — environment, test tools,
  project boundaries and CI scope.
- `<lane>/docs/` — lane evidence and plans; `projects.json` — live registry and
  baselines.
- `docs/history/` and lane history directories — preserved journals and release
  archives.

## 6. Known environment gotchas

- The standard container and CI build mGBA 0.11.0 from a pinned source tarball
  to `/opt/mgba-0.11.0` and link `/usr/games/mgba` to its SDL executable.
  Headless runs need `SDL_VIDEODRIVER=x11`, dummy audio and Xvfb with
  `-noreset` (plus `flock` where concurrent `xvfb-run -a` sequences share a
  lane). A blank frame is not a pass. Never add a BIOS.
- A skipped local coverage run is not a pass; see hosted CI. Project harnesses
  handle Linux ASan flags where needed.
- Use `git diff branch -- path` to disambiguate branch/path names. Snapshot
  differences during feature work are not a merge gate.
- Lost/interrupted logs are not evidence; rerun the check.

## 7. Current state and recent task log

Newest first. Detailed entries are in `PROGRESS.md`; this is the short takeover
log.

### 2026-12-29 — Five-lane 8.5.0 in-place refresh

- Refreshed the existing DE, Original OMEGA, BLUE, AIR and SuperFW 8.5.0
  releases from source `3c135fbaca7e17d53f58f991ba0968bd966afe69`; release IDs
  and tags remain unchanged. SuperFW is Build 2565. The DE release remains
  GitHub latest.
- All five full local lane verifiers passed; hosted run `52678812085` passed
  policy and all seven kernel jobs. Every replaced firmware/bundle was
  downloaded and compared byte-for-byte with its candidate. The existing folder art and license bundle hashes are unchanged.
- Refreshed current plugin versions and user-visible feature notes from the
  live release bodies, preserving owner edits and plugin order. Added AIR's
  Satoru v2.0 GB/GBC bundle and rebuilt the SuperFW SD/Lite missing-player ZIP.
  Sponsor buttons are last in each note; plugin roll paragraphs are penultimate.
- Exact asset hashes, sizes, release IDs and workflow evidence are in the five
  lane publication records. Physical qualification remains unchanged: OMEGA,
  BLUE and AIR untested; SuperFW software evidence only.

### 2026-12-26 — mGBA 0.11.0 setup and Xvfb reset-race audit

- Pinned the SHA-verified upstream 0.11.0 source build in the devcontainer and
  kernel CI; a separate no-cache image built from the updated Dockerfile reports
  `/usr/games/mgba 0.11.0`. Headless fixtures force SDL X11 and Xvfb `-noreset`;
  window discovery remains bounded and concurrent DE/OMEGA/BLUE sessions use a
  lane-local lock.
- `make verify-all` passes all five lanes (DE 195s, OMEGA 66s, BLUE 100s, AIR
  200s, SuperFW 510s). Additional standalone SuperFW preview/visual/NOR/Start
  fixtures and the optional pinned Atari diagnostic/runtime fixtures pass under
  0.11.0. `make check-agent`, whitespace and workflow YAML checks pass.
- Kept 0.10.1 historical capture/measurement provenance intact. The OMEGA
  wrapper now checks actual OMEGA seams instead of its deleted stale helper
  fixture; hardware-budget lint skips deleted working-tree paths. Software
  evidence only; no hardware qualification.

### 2026-12-26 — Ordered shared-functional suites and DE test budget

- Added explicit ordered manifests for the 33-test DE/OMEGA/BLUE core and the
  applicable AIR/SuperFW subsets; the cross-lane matrix records implementation
  differences, the initially reported Original OMEGA save-popup artwork gap
  (reclassified 2026-12-29 as not applicable to its save protocol), and
  SuperFW's SYSTEM wrap-scope assertion.
- Full verifiers pass on the dirty integrated worktree based on `90afc3f22e66`:
  DE 136s (47 host scripts/108s), OMEGA 105s (42 host scripts/77s), BLUE 115s
  (36 suites), AIR 199s (25 host scripts/80s and 27 mGBA cases), and SuperFW
  546s. The DE host suite now includes `test-nor-format-host.sh` for
  production-backed format cancellation, confirmation, progress, erase/persist
  failures and catalog clearing, plus `test-nor-write-art-host.sh`; its default
  NOR pipeline replay is 28s instead of the previous 121s write+delete replay.
  The slower delete replay remains optional and its erase/progress behavior has
  focused host coverage. Modified DE/OMEGA/BLUE `draw.c` files carry file-start
  DSSMM attribution headers. Software only.

### 2026-12-24 — DE panels/lookup and harness hardening

- Integrated DE `/SYSTEM` lookup and NOR/boot-menu panels, compacted shared docs, and hardened Xvfb/mGBA fixtures. `make verify-all` passed all five lanes at `e0541158`; branches synchronized, none pruned. Software only.

### 2026-12-23 - 8.5.0 in-place refresh recorded; shared harness fix

- Recorded the 2026-12-22 in-place asset refresh of all five 8.5.0 releases from
  source `ba1b1cad` in the lane publication records and canonical notes. The
  published DE/OMEGA/BLUE/AIR/SuperFW assets were downloaded again on
  2026-12-23 and match the recorded SHA-256 values; SuperFW is Build 2368.
- Current-state pointers now name `ba1b1cad` / Build 2368 (root and lane
  `AGENTS.md`, `README.md`, `docs/AGENT-QUICKSTART.md`,
  `docs/current-builds.md`, `docs/pointers.json`).
- Fixed the shared PogoShell harness failure by removing an unused `u32 res`
  from the DE `Check_file_type`. `make check-agent` passes, and
  `make verify-ezfomegade` passes. Software evidence only; no hardware claim.
- Tracked the pinned PocketNES/PCEAdvance payloads under
  `third_party/payloads/` and PCEAdvance's `src/fontpal.bin` source input;
  blanket `*.gba`/`*.bin` ignore rules had hidden them, so clean checkouts and
  hosted CI could not build or match the payload manifest. Both payloads match
  `manifest.json` and their vendored source fingerprints.
- Added the per-release missing-player plugin bundle policy. SuperFW SD and
  Lite share one `superfw-plug-bundle-sd-lite.zip`, now attached to
  `v8.5.0-superfw` and recorded in its publication record.

### 2026-12-17 — v8.5.0 assets corrected in place

- Replaced the firmware assets on all five current releases from verified source
  `4ed4d8e5`; SuperFW title now identifies Build 2189. Release bodies match
  canonical lane notes, all seven firmware downloads were byte-compared to the
  local candidates, and existing folder-art/license assets were preserved.
- Full local lane verification passed before publication; hosted lane checks
  passed. AIR remains a prerelease; OMEGA, BLUE and AIR remain hardware-untested.
- Per-lane publication records contain asset SHA-256 values and run evidence.

### 2026-12-07 — Repository-wide boot-pipeline harness

- Added `scripts/boot_harness_common.py` (host bootloader model: FAT12/16/32
  and exFAT chain-following extraction incl. fragmented files, SD image
  creation, SAIR-metadata ROM assembly, mGBA window capture) and per-lane
  boot-harness builders and bridges for ezfair,
  ezfomegade, ezfomega, ezfblue and superfw. Stage 2 wraps only cart-boundary
  symbols (SD sectors, RTC, FPGA-version gate, NOR SET/sav info, keys);
  FatFs, settings parsing, menu drawing and update prompts are stock code.
- Fragmented FAT16/FAT32/exFAT extractions match packaged kernels byte-for-
  byte on every EZ lane; FW-current boots reach each lane's Start screen in
  mGBA (DE/OMEGA/BLUE dismiss the emulated-cart save-error wait with the
  harness B script; AIR FW3 update/cancel paths verified). SuperFW reaches
  the ROM-loader logo; menu boot still needs cart SDRAM-window emulation
  (existing preview harness remains its menu coverage).
- Verification after the change: `make verify-ezfomegade`, `verify-ezfomega`,
  `verify-ezfblue`, `verify-ezfair` and `verify-superfw` all PASS, plus
  `check-isolation`, `check-doc-pointers` and project-isolation tests.
  Software-only evidence; no hardware qualification implied.

### 2026-12-03 — Adversarial offline harness audit

- `make verify-harnesses` passed clean at `2eb4cf6`; details are in
  `PROGRESS.md` and `build/harnesses/20261203T145450Z-60760/run.json`.
- Hardened runner/shared FAT32 tests, added runner/context and AIR header
  checks, removed a duplicate DE test, refreshed the SuperFW baseline and
  clarified offline test guidance. Evidence is software-only.

### 2026-12-03 — Establish experimental EZ-FLASH AIR lane

- Added the root `ezfair/` project, pinned to upstream
  `ceab997cce40f87d99e03dd807818520c577b00a` (Apache-2.0). The current build
  produces only `ezairkernel.gba`; this is not a complete AIR update image or
  a DSSMM menu port. AIR has no physical qualification.
- The dedicated `ezfair` branch was created and synchronized with `dssmm`.
  All six remote branches are synchronized at `b945888`. Hosted full-kernel
  checks passed at `bc45081` on all six branches; the final documentation-only
  sync checks passed at `b945888`.
- `make verify-all` passed locally for all five projects, and the shared
  isolation, merge, agent-flow and documentation checks passed. The AIR
  verifier built the payload in 8 seconds. See `PROGRESS.md` for exact
  evidence and the existing snapshot-baseline exception.

### 2026-12-02 — Offline parallel SuperFW verification

- Refreshed all four `projects.json` input baselines to the fully hosted-
  verified checkpoint `9fe9c41`. This includes the previously unrecorded
  `git init` in the isolated Satoru build wrapper; `scripts/check-snapshots.py`
  now passes for all four projects (341/336/352/234 inputs). No kernel files
  changed during this baseline-only update.

- SuperFW's clean verifier builds SD/Lite in detached local worktrees while
  Chis builds in the primary checkout; dirty/mismatched sources fall back to
  sequential builds. The Satoru vendor tree stays unmodified, with its DSSMM
  patch applied from external temporary storage and no network fetches.
- Local full verification passed in 1,064s at `55da649`; Build 1048 passed the
  three-board image identity/integrity gate. Hosted SuperFW run `46929409813`
  passed at `4ebf37e`. This is software-only; no Build 1048 test package or
  hardware qualification is implied.
- SuperFW lane merged normally at `9a08bf9`; docs clarify that only direct
  per-board builds must be sequential.

### 2026-12-02 — Shared SD-card/PogoShell conformance

- Added an offline shared FAT32 fixture and cross-kernel tests for each lane's
  FatFs, production PogoShell resolver and launch-argument ABI. Third-party
  plugin contents and card protocols remain lane-neutral; the built-in GB/GBC
  runner remains lane-adaptable.
- `make verify-harnesses` passed all four local project verifiers and the
  compositor benchmark. `make check-agent` passed on the final tree and a clean
  worktree at `43ff83a`. Run evidence:
  `build/harnesses/20261202T123929Z-49680/run.json`.
- Hosted checks for `43ff83a` passed on all five branches: dssmm
  `46888861988`, DE `46888886165`, OMEGA `46888887230`, BLUE `46888886960`,
  SuperFW `46888886617`. The commit is synchronized across all branches.
- These tests prove filesystem, lookup and ABI behavior only; they do not
  execute third-party plugin code or qualify physical SD-card behavior.

### 2026-12-02 — Repository-wide offline harnesses

- Added `harnesses/run.py` / `make verify-harnesses` for shared checks, all four
  project verifiers, and a deterministic ARM compositor microbenchmark. The
  run manifest records commit, dirty state, tool versions, durations, exits,
  and logs. Existing lane tests retain storage, plugin and headless screenshot
  coverage; physical qualification is not implied.
- The old shared raw-image path depended on Pogo runner binaries and a
  separately prepared image. Its legacy script now directs users to the
  offline suite; history stays in `docs/shared-sd-validation.json`. Current
  guide: `harnesses/README.md`.
- Clean-worktree `make verify-harnesses` passed at `93267ad` with no ignored
  build outputs or external test assets. The run manifest is
  `build/harnesses/20261202T064101Z-55498/run.json`; hosted all-kernel run
  `46826463091` also passed. See `PROGRESS.md` for measured results.
- Root commit `f0ed8a9` was fast-forwarded to all four hardware lanes. Their
  hosted checks passed: DE `46831125888`, OMEGA `46831134955`, BLUE
  `46831144560`, and SuperFW `46831153616`.

### 2026-11-30 — Selector limited to kernel build inputs

- Owner clarification: changing policy/workflow/tests alters no firmware bytes,
  so it must not rebuild kernels. The selector now schedules all four kernels
  only for shared build inputs (`Makefile`, `.devcontainer/`, `projects.json`,
  `scripts/project.py`); docs, CI policy/workflow scripts and tests run shared
  checks only. Changing the selector itself does not trigger the sweep it
  configures. See `docs/AGENT-WORKFLOW.md` §2.1.
- Local `git diff --check`, `tests/test-project-isolation.py`,
  `make check-agent` and `make check-context` passed. Hosted `46327599831`
  passed with `policy`/`select`/`no-kernel` success and `kernel` skipped,
  confirming a policy-selector change rebuilds no kernel. No firmware source,
  build input or release asset changed.

### 2026-11-30 — Path-scoped CI hardware sync

- Earlier broad-draft rule synced to all five branches at `0bd083c`. Hosted
  hardware runs `46325947439` (BLUE), `46325954553` (DE), `46325960059` (OMEGA)
  and `46325966068` (SuperFW) passed all four kernel jobs, but that rule was too
  broad: no firmware input changed. They remain historical CI evidence only.
- The later docs-only evidence sync at `ce28568` skipped `kernel` on `dssmm`
  (`46327097281`) and all four hardware lanes (`46327187195`, `46327194186`,
  `46327201536`, `46327208371`). All local/remote branches matched and the
  worktrees were clean. No physical qualification or release state changed.

### 2026-11-29 — Path-scoped CI

- Repository rule: build and verify only kernels whose own directory changed.
  `.github/workflows/kernel.yml` now runs shared policy checks in an always-on
  job, selects kernel targets from changed paths/PR refs, and skips unchanged
  kernels. `scripts/project_policy.py --ci-targets` owns the selector and
  `tests/test-project-isolation.py` covers its path/event cases.
- Final selection rule: a project-folder-only change verifies that kernel;
  docs/CI-policy/test changes run shared checks without a firmware build; only
  shared kernel build inputs select all four. Manual dispatch and
  `make verify-all` remain explicit full sweeps.
- Local checks passed at each checkpoint. Hosted `46323870347` first exposed
  that an empty matrix marks the run failed; an explicit `no-kernel` job fixed
  it. Draft-rule runs `46324074722`, `46324306792`, `46324699262` and the four
  hardware syncs above are historical evidence of the intermediate selector,
  superseded by the build-input-only rule recorded here.

### 2026-11-29 — Agent workflow and pointer lint

- Added the low-output `scripts/agent-flow.py` path for status, verify, scoped
  commit, push, merge and sync, plus `docs/AGENT-WORKFLOW.md` with the harness
  first-pass checklist and evidence boundary. See
  `docs/AGENT-QUICKSTART.md` §3.
- Added `docs/pointers.json` and `scripts/check-doc-pointers.py`; CI and
  `make check-agent` now fail broken links/anchors, missing entrypoint pointers,
  stale current-state phrases and forbidden old "current" claims.
- Fixed stale current-state pointers across the quickstart, release index,
  isolation/local/harness docs, root journals and project charters. Current
  state now has four 8.4.3 normal releases at `dcc53bc`, with the SuperFW tag
  in place at corrected Build 928 source `4093e38`.
- Docs/tooling only. Local `git diff --check`, `make check-agent` and
  `make check-context` passed; no firmware suite was rerun. Hosted run
  `46291819132` failed the pointer preflight on all four lanes because the
  ignored generated directory `superfw/build/` exists locally but not in a fresh
  checkout; it was added to the generated-path allowlist. Hosted runs
  `46292049648` (`8fb9813`) and `46293117670` (`e72c9a2`) passed all four
  isolated lanes. All hardware lanes were fast-forward synced and pushed to
  `e72c9a2`; their runs `46294155433` (BLUE), `46294165105` (DE),
  `46294174918` (OMEGA) and `46294185702` (SuperFW) passed. No firmware input
  changed and no physical qualification is implied. Next: continue §8.

### 2026-11-29 — SuperFW in-place correction

- Owner-authorized replacement of `v8.4.2-superfw` assets with Build 928 from
  source `4093e38`, fixing the 19px clock-corner alignment and accent persistence.
  Local `make verify-superfw` and hosted run `46274275362` passed; all four
  downloaded assets matched staged bytes. DE remains `/releases/latest`.
- Evidence: `superfw/docs/build-928-validation.json` and
  `superfw/docs/releases/v8.4.2-superfw-publication.json`. No physical result is
  inferred; only earlier Build 822 has owner Chis observations.

### 2026-11-29 — 8.4.2 release checkpoint

- Source `0667532be999f6d0f43a8e01380b679989d6b074` is tagged for all four
  normal 8.4.2 releases. SuperFW reports Build 911 at that source.
- Clean `make verify-all` exited 0: DE, OMEGA, BLUE and SuperFW PASS, including
  sequential SD/Lite/Chis builds and native/mGBA fixtures. Hosted isolated
  kernel run `46266218456` passed all four. Snapshot and isolation/merge checks
  passed. These are software results, not physical qualification.
- All ten downloaded release assets matched the staged bytes. DE is verified
  by GitHub `/releases/latest`; `folder-art.zip` passed its 27 Title-canvas check.
- A new full GitHub clone at the `v8.4.2` tag built all six board images with
  no private input or prior output; each rebuilt image matched the published
  downloaded bytes. The tagged history reports SuperFW Build 911.
- README GIFs now show real fictional title/Box artwork, NES and Game Boy cover
  proportions, and the transparent `R` folder. Gradient placeholders were
  removed from the EZ-FLASH previews. Native fixture changes were merged from
  each hardware lane; all five branches were synchronized at the tag source.
- Superseded OMEGA/BLUE Test 5 release bodies and asset metadata are archived
  under `docs/history/releases/`; retain their tags when removing pages.

### 2026-11-26 — SuperFW Build 822 published

- Rebuilt sd/lite/chis from `2f73b53b` in a clean detached worktree; all three
  hashes match `superfw/docs/build-822-validation.json`.
- Published the normal release `superfw-build822` with `superfw-sd.fw`,
  `superfw-lite.fw`, `superfw-chis.fw` and the full `folder-art.zip`. All
  downloaded assets are byte-identical. Notes follow the Build 769 cumulative
  format and add the 822 cartridge icons, DE-aligned settings spacing and PCE
  return fix.
- `--latest=false` again selected 822 as latest; DE `v8.4.1` was restored with
  REST `make_latest=true` and the endpoint re-verified. See
  `superfw/docs/releases/superfw-build822-publication.json`.
- Build 827 remains the newer local software checkpoint and is not published.

### 2026-11-26 — root journal restructure

- The three overgrown root documents were split by purpose and their full
  originals archived under `docs/history/root-journals-2026-11-26/`. No firmware,
  build or release change. This restructure is a universal root change and
  belongs on `dssmm`, then syncs outward.

### 2026-11-24/25 — SuperFW Build 827 RAM workspace; Build 822 hardware test

- `superfw` lane: Build 827 (`db4e640`) added `menu_workspace.c/.h`, a leased
  union of the 9,600 B artwork hot copy and 8,192 B settings snapshot, recovering
  about 8,144 B of main EWRAM while preserving slot/capacity/stack limits.
  Focused host/FAT16/FAT32/ARM/linked/native checks pass; the first full verifier
  stopped on a fixed 5 s fixture marker, which was replaced with bounded polling.
  Evidence: `superfw/docs/build-827-validation.json`.
- Build 822 (`2f73b53b`) was the public and Chis hardware-test image at that
  checkpoint: `hardware-test/superfw/build822/` (local, ignored).
  Owner observations on Chis: boots; Atari games load and Exit works; PCE games
  load and PCE Exit now works. The build adds HuCard, NGP/NGPC and Atari icons;
  the owner had reported the PCE icon as generic on Build 769, but icon
  appearance on 822 was not separately confirmed. Exact plugin revision was not
  stated. No SD/Lite or full Atari qualification.
- Atari 2600 plugin development moved to <https://github.com/voluptuary/a26.gba>.
  The owner upload remains only as provenance metadata; the obsolete ZIP was
  removed with authorization.
- At the 2026-11-24/25 checkpoint the superfw lane was ahead of `dssmm` and
  public SuperFW was still Build 769. Build 822 was published on 2026-11-26;
  Build 827 remains unpublished.

### 2026-11-24 — SD-launch corrective releases and README

- Published DE 8.4.1, OMEGA 8.4.1 Test 5 and BLUE 8.4.1 Test 5 after the
  optional-SD-alias/clipped-name fixes were reproduced with native launch
  fixtures. All assets matched; DE latest verified; OMEGA/BLUE hardware remains
  untested.
- Root README gained real native menu GIFs and original sample art. Capture uses
  stock mGBA/Xvfb/xdotool/Pillow; these are documentation references only.
- Fork reproducibility: devcontainer feature lock committed, all six board builds
  documented, full-clone requirement recorded.

### 2026-11-23 — SuperFW Builds 759/769

- Both published normally with full assets/CI. PCE Exit/icon issues remained and
  were reported by the owner on 769. `--latest=false` failed to preserve GitHub's
  latest release; it was restored with an explicit REST `make_latest` and
  re-verified.

### 2026-11-17 — SuperFW Build 667 settings fix

- Withdrawn Build 640/Test 6 froze on Interface settings. The cause was a GCC
  16.1.0 ARM Thumb-1 IPA-RA caller/callee register-clobber bug; SuperFW disables
  IPA-RA locally. Save-on-exit/cooperative verified settings and a permanent
  native linked-ARM fixture were added. Build 667 published; only Chis has owner
  hardware observations.

### 2026-12-12 — 8.5.0 follow-up fixes and adversarial audit

- Owner-uploaded music/video default-art masters are embedded lane-wide
  (sentinel-encoded transparency in the blobs). The embedded loaders mark
  video art DST1 so carousel motion treats sentinel sprocket holes as
  transparent; verified in the mGBA light-theme preview through the real
  embedded loader and by byte-exact blob comparison. AIR also reports
  transparency for video so its scaled draws skip sentinels.
- Fixed a launch-error panel artifact on DE/OMEGA/BLUE: SD/NOR
  launch-failure returns in the browser loop now set
  `launcher_restore_popup_region`, so the File error panel region is
  restored on redraw instead of leaving its top bar/margins visible while
  scrolling (worst in vertical carousel). DE full verifier passes.
- SuperFW gained the EZ-style `CUSTOM/<extension>.bmp>` artwork fallback
  candidate (after name/game-code paths, non-custom provenance); artwork
  host tests and all three board builds pass. Known gap: no dedicated
  .mp3 list icon on SuperFW.
- Audit baseline verified: doc pointers, project isolation/merge checks,
  and the DE/OMEGA/BLUE verifiers pass; published 8.5.0 assets and hashes
  re-verified against GitHub (DE remains latest). Current-state docs
  (QUICKSTART §5, current-builds, lane AGENTS checkpoints, this §7/§8)
  refreshed to 8.5.0.

### 2026-12-18 — pogo.gba plugin roll; 8.5.0 assets refreshed in place

- Rolled the built-in plugins to their current pogo.gba pins: Satoru v1.13
  (`d361a2e`), GBAmp3 v1.0.9 (`196d141`), GBAtxt v1.0.2 (`75ef05a`), GBAvid
  v1.0.5 (`b3a1c08`, unchanged), Image Viewer v1.0.4 (`26e45aa`), NGPGBA
  v0.6.6 (`3dbfd2c`), PCEAdvance v7.7.4 (`905b249`), S8GBA v1.1.13
  (`9cc8eee`) and Atari 2600 v0.3.18 (`f45d079`). Card, PogoShell-loader
  and save-state adaptations were retained; the FluBBa notices were
  corrected (only GBA_Shared is MIT).
- Commits `d9ac604f` (vendor refresh and lane pins) and `1f6826c2`
  (release notes, current-state docs, release-refresh rules). The
  five-lane release sweep at the clean tree passed (DE 122s, OMEGA 171s,
  BLUE 95s, AIR 254s, SuperFW 1620s with `DSSMM_ARM_IGM=1`); hosted
  isolated-kernel CI run `50351414346` succeeded for all five lanes and
  the three SuperFW boards.
- Release binaries rebuilt at `d9ac604f` (SuperFW Build 2262) and uploaded
  in place of the old 8.5.0 assets; the downloaded replacements matched
  byte-for-byte. DE `ezkernelnew.bin` `45b6d0fe`, OMEGA `ezkernel.bin`
  `81f8b92b`, BLUE `ezbluekernel.bin` `748160ff`, AIR `ezairkernel.bin`
  `70519113`, SuperFW SD `4a99fc2d` / Lite `4d67cc24` / Chis `1253ced2`.
  The folder-art and license-update archives were preserved and DE remains
  latest. No hardware qualification is claimed.

### 2026-12-18 (second) — EZ carousel press-vs-hold timing fix

- DE/OMEGA/BLUE now use fixed launcher timings (`setRepeat(10,5)`) instead
  of the adaptive thumbnail-based repeat delay; AIR uses the same fixed
  timing. The 5-frame animation trajectory reduced by `4d3b011b` is
  restored, so a tap advances once and a hold steps once per full
  animation. Folder and file carousel pacing is unified.
- Commit `3da55d69`; four EZ lane verifiers passed (DE 131s, OMEGA 178s,
  BLUE 113s, AIR 250s). Rebuilt assets: DE `ezkernelnew.bin` 1,957,200
  (`c65fb9c8`), OMEGA `ezkernel.bin` 1,952,792 (`e0a956f2`), BLUE
  `ezbluekernel.bin` 2,124,252 (`1dd4293c`), AIR `ezairkernel.bin`
  2,123,424 (`e0a1a387`). SuperFW is unchanged at Build 2262 / `d9ac604f`.

### 2026-12-18 (third) — pogo.gba plugin roll and 8.5.0 asset refresh

- Rolled Atari 2600 v0.3.19 (`75e1f1b`), GBAmp3 v1.0.10 (`baf0aa3`) and
  NGPGBA v0.6.4 (`e80820e`, renumbered upstream rebuild). The local
  a26.gba equals the official release asset. Commit `4c457320` carries the
  vendor refresh, pins and notes; all five lane verifiers passed (DE 105s,
  OMEGA 169s, BLUE 93s, AIR 255s, SuperFW 1546s with ARM IGM replay).
- Rebuilt release binaries at `4c457320` (SuperFW Build 2269): DE 1,957,800,
  OMEGA 1,953,392, BLUE 2,124,252 (sealed), AIR 2,123,424, SuperFW SD/Lite/Chis.
  In-place upload and downloaded verification follow hosted CI. No hardware
  qualification is claimed.

### 2026-12-19 — SuperFW adopts the EZ-FLASH fixed carousel trajectory

- `superfw/src/browser_motion.h` now uses the EZ lanes' fixed five-frame
  progress table instead of a halving formula, with per-move state for
  mid-animation retargets. Commit `cec602c0`; `verify-superfw` passed with
  `DSSMM_ARM_IGM=1` (1589s).
- SuperFW board images rebuilt at Build 2277 (source `cec602c0`): SD
  `8715a279`, Lite `86b2dc80`, Chis `8d6bca9d`. The EZ lane assets are
  unchanged because their kernels do not embed the git build number.

### 2026-12-19 (second) — SuperFW Build 2277 published

- The v8.5.0-superfw assets were replaced in place with Build 2277 (source
  `cec602c0`): SD `6e4aa00f`, Lite `d69bfb7d`, Chis `e80dea07`; the downloaded
  files matched byte-for-byte. The release notes and title now record Build
  2277 with the carousel trajectory, Interface settings cleanup and Hide
  system files fixes. Hosted CI run `50508540693` succeeded. No hardware
  qualification is claimed.

### 2026-12-19 (third) — release notes restored to owner-edited bodies

- Reconstructed all five 8.5.0 release bodies from the owner-curated snapshots
  saved at session start, re-applying only the requested deltas (current plugin
  versions, linked plugin names, one dated bottom roll note, SuperFW Build
  2277 and its kernel changes). Content the owner had deleted is not re-added.
- Added the rule to AGENTS.md section 6 and docs/releases/README.md: the live
  release body is authoritative; never re-add deleted note text or upload a
  whole canonical notes file over owner edits.

### 2026-12-19 (fourth) — nested build isolation; bundled AIR asset decode check

- The AIR mGBA fixture passes BUILD/TARGET/OUTPUT/SOURCES/CFILES/LDFLAGS to its
  make, and make exports command-line variables to recipes. Nested plugin
  builds therefore compiled with the outer target names and could lose their
  expected ELF output (seen as an intermittent missing s8gba.elf). All 33
  plugin build scripts now unset those variables alongside MAKEFLAGS/MFLAGS
  before invoking their own make.
- ezfair/tests/test-image-bin.py decodes every image region of the pinned
  upstream image and of the shipped DSSMM-themed image exactly as the renderer
  would, and checks the colour table is not erased.
- verify-ezfair PASS (290s); AIR fixture all 27 cases pass.

### 2026-12-19 (fifth) — AIR DIR label fix published

- v8.5.0-air ezairkernel.bin replaced in place with the `e6eb969a` build
  (2,123,424 bytes, SHA-256 `a820d779`), downloaded and verified. The release
  body was updated by appending one kernel-fix bullet to the existing notes.
  Hosted CI run `50542666121` succeeded; the other AIR assets were preserved.

### 2026-12-29 — pogo.gba plugin roll and hardware-test builds

- Build 2546 source `d38fb9f8`: stripped Satoru v2.0 (`e2ca54eb`), 2600 GBA
  v1.0.0 (`d1b1269a`), and GBAvid v1.0.6 (`6a2dcd7a`). SuperCard SD and Lite
  stay pinned to Satoru v1.20. Chis retains all previous players, including
  cheat-enabled Satoru v2.0, with the two-part SDRAM asset copy around the
  fixed NOR payloads. AIR stages Satoru under `SYSTEM/PLUG` separately.
- All five lane verifiers and `make check-agent` passed.
  Logs: `build/verify-ezfomegade.log`, `build/verify-ezfomega.log`, `build/verify-ezfblue.log`,
  `build/verify-ezfair.log`, and `build/verify-superfw.log`. The Chis linked
  boot replay verified the full plugin directory, original NOR offsets,
  and raw firmware, patch database, and fonts. No physical results yet.
- DE and Chis test files, instructions, and hashes are under
  `hardware-test/ezfomegade/d38fb9f8/` and
  `hardware-test/superfw/build-2546/`. The superseded staged Build 2524
  files were removed after verifying both replacements. No release uploaded.

Earlier history is condensed in `PROGRESS.md` and fully archived in
`docs/history/root-journals-2026-11-26/`.

## 8. Immediate next steps

1. Continue SuperFW parity work (settings layout/persistence, plugin exit,
   NOR/artwork edges, SD/Lite behavior) in `superfw/`, using the native visual
   fixtures and physical owner observations where available.
2. Keep the EZ-FLASH lanes correct with focused regression fixtures. Physical
   OMEGA/BLUE qualification and the affected Recent-artwork report remain open.
3. Use `hardware-test/<lane>/<build>/README.md` for physical test instructions;
   preserve the original Build 911 source `0667532b`. The current SuperFW
   release is `v8.5.0-superfw` / Build 2368 (source `ba1b1cad`; tag `b675fb7`;
   assets refreshed in place, see the publication record). Only earlier Build 822 has
   board-identified Chis observations. SD/Lite remain without physical
   qualification. (8.4.3 Build 1096, source `5335137`, is historical.)
4. Do not recreate withdrawn Build 640/Test 6 or resume Atari engine work here.
5. Continue AIR menu parity in `ezfair/`. The local DSSMM-themed update and
   remaining parity work are documented in the [AIR handoff](ezfair/HANDOFF.md).
   Hardware qualification remains open.
