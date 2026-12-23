# DSSMM cold-start handoff

Purpose: let an agent who knows nothing about this workspace rebuild it, verify
it, and resume the last task after an abrupt stop. Read `AGENTS.md` first for
mission/rules, then this file, then `PROGRESS.md` and the owning project's
`AGENTS.md`/`HANDOFF.md`/`PROGRESS.md`.

If you only need the current continuation, jump to
[§7](#7-current-state-and-recent-task-log) and [§8](#8-immediate-next-steps).

For a compact read order, commands, evidence pointers and search hygiene, see
[`docs/AGENT-QUICKSTART.md`](docs/AGENT-QUICKSTART.md). Per-project `HANDOFF.md`
and `PROGRESS.md` are large append-only journals; grep their headings instead of
reading them whole.

## 1. What this repository is

DSSMM is a DS-style menu firmware family in one shared tree:

| Directory | Hardware | Installable output |
| --- | --- | --- |
| `ezfomegade/` | EZ-FLASH OMEGA Definitive Edition Rev. A/B | `ezkernelnew.bin` |
| `ezfomega/` | Original EZ-FLASH OMEGA | `ezkernel.bin` |
| `ezfblue/` | Newer EZ-FLASH OMEGA DE B / BLUE | `ezbluekernel.bin` |
| `ezfair/` | EZ-FLASH AIR experimental upstream port | `ezairkernel.gba`; `build-package/ezairkernel.bin` is the installable package |
| `superfw/` | SuperCard SD / Lite / SuperChis | `build/<board>/superfw.fw` |

The first three are the OMEGA-family kernels and are **not interchangeable**.
SuperFW is an independent GPL fork for SuperCard-family carts. Root contains only
universal environment, build dispatch, CI, policy, docs, licensing and shared
journals.

Published state (re-verify on GitHub; see `docs/current-builds.md`):

- DE `v8.5.0` — stable/latest.
- Original OMEGA `v8.5.0-omega` — normal release, hardware-untested.
- BLUE `v8.5.0-blue` — normal release, hardware-untested; sealed stock-size
  image, official FPGA update required.
- AIR `v8.5.0-air` — prerelease, hardware-untested.
- SuperFW `v8.5.0-superfw` — Build 2368 normal release, assets from `ba1b1cad`; tag `b675fb7`;
  software-qualified for all three boards, no board-specific physical
  qualification recorded for 8.5.0.

Build 822 remains the latest board-identified Chis image. Corrected Build 928
has not had physical owner testing; SD and Lite remain physically untested.

## 2. Rebuild from zero

### 2.1 Prerequisites

- Git.
- Docker (Docker Desktop with WSL2 integration on Windows, or Docker Engine on
  Ubuntu). Keep the clone in the Linux filesystem (`~/src`, not `/mnt/c`).
- VS Code with the Dev Containers extension. On Windows also install the WSL
  extension.
- No host devkitPro, Python packages or emulator installation is required for the
  container path.

### 2.2 Clone

```sh
mkdir -p ~/src && cd ~/src
git clone https://github.com/voluptuary/dssmm.git
cd dssmm
code .
```

Use a **full clone**, not a shallow checkout: SuperFW's build number is derived
from `git rev-list --count HEAD`.

Then run **Dev Containers: Reopen in Container** from the VS Code command
palette. The first build downloads `devkitpro/devkitarm:20260610` and the feature
layers; allow it to finish, then open a new terminal inside the container.

The image supplies devkitARM/libgba/Maxmod/GBA rules, GCC/G++/Make, CMake,
Cppcheck, lcov, Git/GitHub CLI, Python 3 with Pillow/Unicorn/PyYAML/setuptools,
Node 24, zlib/OpenSSL headers, and `mgba-sdl`, `xvfb`, `xauth`, `xdotool`.
`DEVKITPRO=/opt/devkitpro`, `DEVKITARM=/opt/devkitpro/devkitARM`.

### 2.3 If the devcontainer is corrupt or will not start

Work through these in order; none require deleting the repository:

1. Check the config is not locally damaged:
   ```sh
   git status --short .devcontainer
   git restore .devcontainer   # only if you see unintended local edits
   ```
2. In VS Code run **Dev Containers: Rebuild Container**. If it still fails, run
   **Dev Containers: Rebuild Container Without Cache**.
3. If the container record itself is broken, remove just that container and let
   VS Code recreate it:
   ```sh
   docker ps -a
   docker rm -f <dssmm-container-name>
   ```
   Do not delete the workspace folder, the bind-mounted clone, or unrelated
   containers/volumes.
4. Check Docker itself:
   ```sh
   docker version
   docker run --rm hello-world
   ```
   On Windows/WSL restart Docker Desktop and run `wsl --shutdown`, then reopen
   Ubuntu. On Ubuntu ensure the daemon is running (`systemctl status docker`).
5. If the base image will not pull or disk is full, free space carefully
   (`docker system df`, then remove clearly unused images/build cache) and pull:
   ```sh
   docker pull devkitpro/devkitarm:20260610
   ```
6. If feature downloads fail, rebuild while online;
   `.devcontainer/devcontainer-lock.json` is tracked and pins the feature
   versions. Do not hand-edit it.
7. Last resort: native Ubuntu toolchain (no container). Install the devkitPro
   GBA toolchain and host dependencies, then set the environment:
   ```sh
   sudo apt-get update
   sudo apt-get install -y build-essential git gh make cmake cppcheck lcov \
     python3 python3-pil python3-unicorn python3-yaml python3-setuptools nodejs \
     zlib1g-dev libssl-dev mgba-sdl xvfb xauth xdotool
   # devkitPro pacman (see https://devkitpro.org/wiki/Getting_Started):
   # install devkitpro-pacman, then:
   sudo dkp-pacman -S gba-dev
   export DEVKITPRO=/opt/devkitpro
   export DEVKITARM=$DEVKITPRO/devkitARM
   export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH
   ```
   Verify `arm-none-eabi-gcc --version`, then run the build commands below.

The standard container is documented in `docs/local-development.md`; keep that
file, `.devcontainer/Dockerfile` and this handoff consistent when changing the
environment. Never add a GBA BIOS to the image, repository or releases.

### 2.4 Recover ignored/local assets after a workspace loss

Re-cloning restores all tracked sources, tools and native fixtures, including
`release-assets/folder-art.zip` (tracked together with
`release-assets/gba-title-art.zip`). Verify the archive before a release:
  ```sh
  python3 scripts/prepare-folder-art.py release-assets/folder-art.zip --check
  ```
Never substitute a generated letter-only pack. These local items are
intentionally ignored and must be recovered separately:
- `hardware-test/` images — local owner-test artifacts; rebuild from the source
  commit in the matching `validation.json` if needed. Do not assume they are
  tracked.
- `/tmp/dssmm-*` preview worktrees, `/tmp` logs and generated `.elf`/`.gba`/
  `.bin`/`build*` files are disposable. Do not treat an old log as evidence.
- A private BIOS for local experiments stays outside the checkout and is removed
  afterwards.

## 3. Verify the checkout

Run inside the container from the repository root:

```sh
git status --short --branch
make                          # help
make check-isolation
python3 tests/test-project-isolation.py
python3 tests/test-project-merges.py

make ezfomegade && make verify-ezfomegade
make ezfomega   && make verify-ezfomega
make ezfblue    && make verify-ezfblue
make ezfair     && make verify-ezfair
make superfw BOARD=sd
make superfw BOARD=lite
make superfw BOARD=chis
make verify-superfw
```

`make build-all` / `make verify-all` select the projects materialized in the
current working view (all five on a full `dssmm` checkout). In a sparse lane view
they select only that lane. Build SuperFW board variants **sequentially**: they
share intermediates and overlapping direct builds corrupt the result. The
clean `make verify-superfw` path isolates SD/Lite in local worktrees and builds
Chis in the primary checkout; dirty or mismatched trees use sequential builds.

Expected: verifiers exit 0, build inside each project, and SuperFW writes
`superfw/build/<board>/superfw.fw` plus `build-info.json`. Existing SDK/vendor
warnings are not new failures; compare against the recorded evidence.

Optional preview/capture smoke checks (stock mGBA 0.10.1):

```sh
export MGBA_BIN=/usr/games/mgba   # if not on PATH
bash superfw/scripts/test-browser-preview-mgba.sh
bash superfw/scripts/test-background-mgba.sh
```

mGBA does not emulate SuperCard SDRAM/SD protocols; a passing preview is not
cartridge or performance qualification. See `superfw/docs/BACKGROUND-PERFORMANCE.md`.

## 4. Branch and worktree workflow

Branches: `dssmm` (integration/default), `ezfomegade`, `ezfomega`, `ezfblue`,
`ezfair`, `superfw`. All track the same combined tree. Develop only in the matching
project directory on its lane. Never force-push, reset, or delete other
projects to focus a lane.

One clone with branch switching is enough:

```sh
git switch ezfomegade
git sparse-checkout set --cone .devcontainer .github docs scripts tests third_party ezfomegade
make verify-ezfomegade

git sparse-checkout disable
git switch dssmm
```

To integrate: merge/PR the lane into `dssmm` with an ordinary merge commit, then
merge `dssmm` back into the lane to sync. Use merge commits, not squash/rebase,
for long-lived hardware PRs. Direct hardware-to-other-hardware PRs are rejected.
See `docs/isolation.md` for the full policy. AIR's current output is not an
installable upgrade image; do not treat its software build as hardware evidence.

Newer worktrees may exist under `/tmp` (preview/test fixtures). They are not
portable and not required; do not rely on their absolute paths.

## 5. Where the evidence lives

- `docs/current-builds.md` — current validated checkpoints and outputs.
- `docs/local-development.md` — environment, mGBA/Xvfb, capture tools.
- `docs/isolation.md` — layout, sparse views, merge policy, CI scope.
- `docs/releases/` — canonical release notes index and publication evidence.
- `docs/history/releases/` — archived bodies/asset metadata before prunes.
- `superfw/docs/` — Build 822/928 validation (historical 911 retained),
  settings/ARM regression, background/performance, artwork and porting plans.
- `ezfomegade/docs/`, `ezfomega/docs/`, `ezfblue/docs/` — per-card release,
  native-launch and validation records.
- `projects.json` — live registry and release-input baselines.
- `docs/history/root-journals-2026-11-26/` — full pre-restructure root logs.

## 6. Known environment gotchas

- Debian installs mGBA at `/usr/games/mgba`, which may be absent from `PATH`.
  Check `/usr/games/mgba --version`; the tested package is 0.10.1.
- Headless preview needs `SDL_AUDIODRIVER=dummy` and `xvfb-run -a`.
- Do not add a BIOS. Blank mGBA frames are usually an emulator/BIOS/startup
  configuration issue, not a render pass.
- Local `lcov` coverage may be unavailable; hosted CI runs the complete upstream
  suite. Do not count a skipped local coverage run as a pass.
- ASan host harnesses may need `-fno-pie -no-pie` on this Linux setup; the
  project harness already handles this where required.
- `git diff branch directory` can be ambiguous when a branch and directory share
  a name; use `git diff branch -- directory`.
- Snapshot baseline differences during feature work are expected and are not a
  merge gate.
- Interrupted or lost `/tmp` logs are unverified. Rerun the check.

## 7. Current state and recent task log

Newest first. Detailed entries are in `PROGRESS.md`; this is the short takeover
log.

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
