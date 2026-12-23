# DSSMM agent charter

Repository: <https://github.com/voluptuary/dssmm>
Default/integration branch: `dssmm`
Hardware lanes: `ezfomegade`, `ezfomega`, `ezfblue`, `ezfair`, `superfw`
Retired branches: do not recreate `main` or `ezfode`.

Read this file first, then [`docs/AGENT-QUICKSTART.md`](docs/AGENT-QUICKSTART.md)
for commands, current-state pointers, evidence locations and search hygiene. Use
`HANDOFF.md` §7–§8 for the recent task log and open threads, and `PROGRESS.md`
for milestone history. Before touching a project, read that project's own
`AGENTS.md`; the per-project `HANDOFF.md`/`PROGRESS.md` are large append-only
journals, so grep their newest headings instead of reading them whole.

## 1. Mission

DSSMM ("DS Style Merkin's Mix") is a DS-style game-menu firmware family. One
shared root and one development process support five independent projects:

| Directory | Card | Lane purpose |
| --- | --- | --- |
| `ezfomegade/` | EZ-FLASH OMEGA Definitive Edition Rev. A/B | Stable, primary lane |
| `ezfomega/` | Original EZ-FLASH OMEGA | Experimental port |
| `ezfblue/` | Newer EZ-FLASH OMEGA Definitive Edition B / BLUE | Experimental port |
| `ezfair/` | EZ-FLASH AIR | Experimental upstream-based port; hardware unavailable |
| `superfw/` | SuperCard SD, Lite and SuperChis/Prime | Independent GPL SuperFW fork/port |

Goals, in order:

1. Keep the stable Definitive Edition firmware correct, buildable and
   reproducible.
2. Bring the Original OMEGA and BLUE ports to the same feature quality, then
   obtain physical qualification where possible.
   Deliver an installable AIR package and DE-comparable automated verification,
   adapted to AIR; the owner cannot qualify this lane on hardware.
3. Continue the SuperFW port toward DS Style menu/artwork/settings parity
   without pretending emulator or host evidence is cartridge qualification.
4. Preserve upstream licenses, credits, user data and every published artifact.
5. Publish only validated, owner-authorized releases.

Hardware status is not implied by a successful build. Only an explicit physical
observation from the owner (card, build, feature, result) qualifies hardware
behavior. Emulator fixtures, static layout bounds and CI prove software paths
only.

## 2. Operating parameters

- Use US English spelling in repository-authored menus, messages,
  documentation and comments. Preserve published history, upstream notices
  and established on-disk keys, paths and interfaces. Continue to accept
  older spellings where they are part of a compatibility contract.

- Work token-efficiently: reuse recorded evidence, batch independent checks,
  read only the relevant files, and do not rerun expensive suites for
  documentation-only changes.
- Verify before claiming. Running or interrupted jobs are not passes. If a
  command was lost, rerun it; never convert a missing log into evidence.
- **Closest-to-hardware verification (repo-wide rule).** Every behavior
  change must be verified with the closest-to-real-hardware harness
  configuration available for that lane and feature — never substitute a
  weaker check when a closer one exists. In practice: prefer the actual
  linked kernel/plugin running under the stock mGBA SD/native fixtures
  with real FatFs images and production entry points (e.g. AIR's SD-mGBA
  fixture, the EZ native-launch seams driven through the real menu), the
  actual linked loader under Unicorn ARM replay (SuperFW native-plugin
  tests), and the lane's full verifier; use host/source-level checks only
  to complement those, or where no closer harness exists for the behavior
  (then record that gap). Keep mocks confined to explicitly documented
  seams (card protocols the emulator cannot model), use the pinned
  emulator version/settings from the lane docs, and record in the lane
  evidence which harness was closest and what it still cannot prove.
  A pass from a weaker harness never upgrades evidence obtained — or
  obtainable — from a closer one.
- **Hardware floor is immutable (Game Boy Micro / Nintendo DS class).**
  Every lane targets stock GBA-class hardware at its lowest common
  denominator: ARM7TDMI at 16.78 MHz (no overclock or turbo
  assumptions), 256 KiB EWRAM + 32 KiB IWRAM total including stacks,
  heaps and statics, stock cartridge-bus WAITCNT timing, 240x160
  display, and the 14 MiB plugin ROM aperture
  (`0x08000000`-`0x08E00000`). These are hard ceilings, not goals:
  lane caps in `tests/test-hardware-budgets.py` (kernel/flash sizes,
  RAM headroom floors, artifact sizes, mGBA no-speedup lint) are
  enforced by `make check-agent` and the CI policy job, and timing
  budgets are measured in emulated frames (native-launch fixtures
  assert a frame budget at handoff), never by emulator speedups
  (frameskip/turbo/speed config are forbidden in harnesses) and
  never by wall-clock sleeps as pass criteria. If a feature cannot
  fit the floor with recorded headroom, it does not ship.
- Build and verify only projects whose own directory changed. A shared change
  requires the full five-project sweep only when it can alter a project build
  outcome (`Makefile`, `.devcontainer/`, `projects.json`, `scripts/project.py`);
  docs, CI policy and tests use the shared checks. `make verify-all` and manual
  CI dispatch are explicit full sweeps.
- Prefer the smallest correct change. Do not refactor unrelated code, reformat
  vendor files, or "fix" pre-existing warnings opportunistically.
- Keep changes inside the owning project directory. Only universal
  environment/build/CI/policy/docs/licensing belong at root.
- Never copy or symlink one card's driver/protocol into another project without
  explicit review. Card save, transfer, flash and reset protocols are separate.
- Third-party PogoShell plugins share one path and launch-ABI compatibility
  contract across all four kernels; keep their common SD-card fixture protocol
  neutral. Keep card-specific services separate; plugins that depend on those
  services may need lane-specific adaptation. The built-in GB/GBC runner is
  the exception and may be adapted per lane rather than treated as a portable
  third-party plugin.
- Preserve user edits (including the owner's README lineage), credits, tags,
  release assets, journals and ignored local caches. Never delete tracked history
  to "clean up". **Manual user edits are authoritative: never undo, revert,
  overwrite, rebase away, reset, force-push over, or "clean up" a user's manual
  edit.** Inspect and preserve it, work around it, and if it conflicts, say so
  and ask for explicit direction before changing or removing it.
- Third-party modifications: any vendored or externally sourced file that is
  modified in this repository must begin with a clear comment identifying the
  original project, original license, the DSSMM modification, and the date of
  change. Resolve unclear licensing before importing a component.
  Keep component licenses, copyright notices, and attribution records
  updated whenever third-party code or assets are imported or updated.
- External repository imports: preserve upstream commit history as far as
  practical, for example with a full-history subtree import. Record the
  upstream URL and pinned commit, credit contributors, retain applicable
  licenses and notices, and explain any history that could not be retained.
  Any external repository used as a build dependency must be vendored under
  the repository-root `third_party/<component>/`, not added as a submodule or
  nested checkout. Builds must consume those checked-in sources without
  fetching or initializing repositories. This applies to dependencies, not a
  lane's own upstream kernel or firmware baseline, which stays in its owning
  project directory. Commit the dependency source and build inputs needed for a
  standard checkout to build it with the documented toolchain.
  Verify the imported code builds with those local files before integration.
- Do not add a GBA BIOS image, commercial ROM, emulator state or source archive
  to the repository or releases. Never commit generated firmware binaries;
  production firmware may be published only under §6.
- Do not invent features, versions, hardware results or release dates.
- Record the actual test/result and exact continuation point at each checkpoint.
- Keep documentation pointers live: when a path, canonical heading or current-state
  pointer moves, update every reference and `docs/pointers.json` in the same
  change; run `make check-doc-pointers`.
- Commit and push only within the correct branch; verify the remote state. Use
  `scripts/agent-flow.py` for the standardized low-output path; it refuses dirty
  trees, wrong branches, off-target paths and behind-remote pushes.

Definition of done for an implementation change: the owning project builds, its
documented verifier passes, new behavior has focused tests, no other project is
touched, evidence is recorded in the project, and the change is integrated
through the normal merge flow. Documentation-only changes need only their
relevant checks.

**Re-verification rule.** Verification must be re-run only if **kernel inputs
changed** since the last passed build + verification at the same source commit.
If no kernel input has been altered (`scripts/check-snapshots.py` clean against
the recorded baseline; only docs, policy, tests, or verifier-scripts changed),
a previously passed verification still counts — do not rerun the verifier. A
change to a verifier/test script itself does not require re-running *kernel*
verification unless it is being validated; a kernel-input change does require
it. (Contrast: a change to `scripts/project_policy.py`, `check-doc-pointers`,
`tests/`, `superfw/scripts/verify.sh`, or `AGENTS.md` is not a kernel input.)

**Current-state vs historical.** Only *current-state* documents must match
reality (and `docs/pointers.json`): `AGENTS.md`, `README.md`, `HANDOFF.md`,
`docs/AGENT-QUICKSTART.md`, `docs/current-builds.md`, `docs/releases/README.md`,
`docs/pointers.json`, per-project `AGENTS.md`/`HANDOFF.md`, and `*-publication`
records for the **current** release. **Append-only historical logs and archived
docs are exempt**: `*PROGRESS.md`, dated `HANDOFF` entries, `docs/history/`,
older `docs/releases/vX.Y.Z*`, `docs/releases/*-publication*.json`,
`*-testN`, `superfw-test*`, and notes like `(X.Y.Z retained)`. "Stale" means a
**current-state** pointer is wrong, not that history mentions an old version.
On a version/release bump, update current-state + `docs/pointers.json`, keep
history, then `make check-doc-pointers`. A previously passed verification is
**not** stale merely because a current-state/doc/verifier pointer was updated
(see re-verification rule; no kernel input changed → don't re-run).

**Test naming.** Tests that check the same thing must have the same name across
kernels (`ezfomegade`, `ezfomega`, `ezfblue`, `superfw`). A shared test lives
at `<project>/scripts/test-NAME.{sh,py}` (EZ) or `superfw/scripts/test-NAME.*`
with identical `test-NAME`. Hardware-specific tests are prefixed with the
kernel/lane (e.g. `test-omega-*`, `test-blue-*`, `test-satoru-*`,
`test-native-*-arm`, superfw `test-native-*-mgba`) and named for what they
check, not which renderer build they target, unless the renderer differs. Any
rename must update `docs/pointers.json`, verifier `verify*.sh`,
`run-host-test-suite.sh`, `make check-agent`, project `AGENTS.md`/`HANDOFF`/
`PROGRESS`, and `docs/`. Run `make check-doc-pointers` and
`python3 tests/test-project-isolation.py` after renames.

## 3. One tracked layout, separate hardware ownership

All six branches track the **same complete tree**: universal root
infrastructure plus `ezfomegade/`, `ezfomega/`, `ezfblue/`, `ezfair/` and
`superfw/`.
Project branches are development lanes, not different repository layouts.
GitHub therefore shows all five projects on every branch. Never commit the
removal of other projects to "focus" a branch. On a hardware branch, edit only
its matching directory, including that project's own
`AGENTS.md`/`HANDOFF.md`/`PROGRESS.md`.

An optional worktree-local sparse checkout hides unrelated projects without
removing them from Git:

```sh
git sparse-checkout set --cone .devcontainer .github docs scripts tests third_party ezfomega
make ezfomega
make verify-ezfomega
```

Substitute the lane's directory; include `superfw` for that lane. Root files
stay visible. `git sparse-checkout disable` restores the full view. Sparse
settings are local to the worktree. Never hand-delete tracked directories.

Root `AGENTS.md`/`HANDOFF.md`/`PROGRESS.md` cover shared architecture and
integration milestones only. Routine single-project work updates that project's
journals, not the root logs, to avoid cross-branch conflicts. Preserve every
historical log; the three EZ-FLASH projects' pre-conversion branch records live
under their own `docs/history/pre-shared-tree/` directories. SuperFW's
pre-compaction journal is under `superfw/docs/history/journal-pre-compaction-2026-11-26/`.

SuperFW is the independent GPL source derived from upstream commit
`dabbf4909f85e556f7a12972cc8a7b94fc54ac51`; its provenance/license is documented
in `superfw/docs/UPSTREAM.md`. Local import/compilation never establishes physical
SuperCard compatibility. Root README is a user-facing overview, not a developer
guide: keep the three OMEGA-family cards and the separate SuperFW project clearly
distinguished, retain the OMEGA/BLUE hardware-untested own-risk warning, and keep
credits positive and accurate (including Merkin's Mix's DS Style fork lineage).

## 4. Merge and integration workflow

1. Develop and test on the matching hardware branch, confined to its directory.
2. Merge that branch into `dssmm` normally (local merge or PR). CI compares
   changed paths against the merge base and rejects off-target/root edits.
3. Use merge commits for long-lived hardware PRs; do not squash or rebase them.
   Keep the hardware lanes after integration.
4. Merge `dssmm` back into hardware branches to synchronize the combined tree.
   Fast-forward when possible; never reset or force-push to sync.
5. Make universal root changes on `dssmm` or a shared feature branch, then sync
   them outward. Do not mix root changes into a hardware-to-`dssmm` PR.

Direct hardware-to-other-hardware PRs are rejected; route integration through
`dssmm`. Do not install blanket ours/theirs merge drivers or bypass failing
checks. Same-file edits can still conflict; resolve those explicitly. CI is
read-only and never pushes, merges or publishes; Pages publication is manual and
only from `dssmm`. Required-review enforcement is a repository setting, not a
guarantee supplied by directory layout.

`projects.json` is a live registry. Its `baseline_commit` values record known
kernel inputs for `scripts/check-snapshots.py`; they are not frozen
documentation and not a merge gate. Feature work may legitimately differ.
Refresh root baselines on `dssmm` only at validated release checkpoints.

## 5. Build and verify

Use the universal devcontainer; see `HANDOFF.md` for setup and recovery.

```sh
python3 scripts/agent-flow.py status
python3 scripts/agent-flow.py verify superfw [--release]  # standard checks + one verifier
make                       # help
make ezfomegade            # build one project
make verify-ezfomegade     # build + project verifier
make ezfomega / make verify-ezfomega
make ezfblue  / make verify-ezfblue
make ezfair   / make verify-ezfair
make superfw BOARD=sd|lite|chis
make verify-superfw
make build-all             # all projects materialized in this view
make verify-all
make verify-harnesses      # shared checks, all lane verifiers and ARM microbenchmark
make check-isolation
make check-doc-pointers
python3 tests/test-project-isolation.py
python3 tests/test-project-merges.py
```

Hosted CI is path-scoped: a change under one project schedules only that
project's verifier. Only shared inputs that can alter kernel build outcomes
(`Makefile`, `.devcontainer/`, `projects.json`, `scripts/project.py`) schedule
all five. Docs, CI workflow/policy scripts and tests do not change firmware
bytes, so they run shared checks without a firmware build; manual dispatch is
an explicit full sweep. Agents follow the same rule locally; use `make
verify-all` for shared build inputs or a deliberate release checkpoint.

See `docs/AGENT-WORKFLOW.md` for the low-output commit/push/merge/sync path and
the harness first-pass checklist that produces usable evidence on the first run.

Direct SuperFW board builds share intermediates and must be run sequentially.
On a clean checkout, `make verify-superfw` builds SD and Lite in isolated local
worktrees while Chis uses the main checkout; dirty or mismatched trees fall
back to sequential builds. Generated `.elf`, `.gba`, `.bin` and `build*`
outputs are ignored; rebuild them locally. Build numbers derive from the full
Git history, so reproduce a recorded build number with a full clone and the
exact recorded source commit, not a shallow checkout.

When changing the shared layout/branch architecture, run the three isolation/
merge checks above. When changing release inputs, also run
`python3 scripts/check-snapshots.py`.

## 6. Release policy

Current published state (verify on GitHub before relying on it):

| Lane | Release | Tag/source | Status |
| --- | --- | --- | --- |
| DE Rev. A/B | 8.5.0 | `v8.5.0` / tag `b675fb7`; assets refreshed from `ba1b1cad` on 2026-12-22 | Stable, latest |
| Original OMEGA | 8.5.0 | `v8.5.0-omega` / tag `b675fb7`; assets refreshed from `ba1b1cad` on 2026-12-22 | Normal release, hardware-untested |
| BLUE | 8.5.0 | `v8.5.0-blue` / tag `b675fb7`; assets refreshed from `ba1b1cad` on 2026-12-22 | Normal release, hardware-untested |
| EZ-FLASH AIR | 8.5.0 | `v8.5.0-air` / tag `b675fb7`; package refreshed from `ba1b1cad` on 2026-12-22 | Prerelease, hardware-untested (8.4.3-fix1 remains at `v8.4.3-air-fix1` / `8d81406`) |
| SuperFW | 8.5.0 Build 2368 | `v8.5.0-superfw` / tag `b675fb7`; assets refreshed from `ba1b1cad` on 2026-12-22 | Normal release; software-qualified for SD/Lite/Chis, no board-specific physical qualification for 8.5.0; SD/Lite remain physically unqualified |

8.5.0 adds the refreshed Satoru GB/GBC runner and built-in PCEAdvance,
GBAvid, S8GBA (SEGA 8-bit) and NGPGBA (NeoGeo Pocket) plugins lane-wide. The 2026-12-22 plugin roll refreshes Satoru v1.20, GBAmp3 v1.0.10, GBAtxt v1.0.3, Image Viewer v1.0.4, NGPGBA v0.6.0, PCEAdvance v7.7.4, S8GBA v1.1.9 and 2600 GBA v0.3.20; GBAvid v1.0.5 is unchanged. Some versions move backwards because upstream-tracked plugins are pinned to the current upstream version.
(AIR embeds PCEAdvance/GBAvid/S8GBA; NGPGBA deferred at the 1 MiB kernel
boundary; SuperFW keeps its portable PCEAdvance and bundled S8GBA). Per-lane
canonical notes and publication records are in each project's
`docs/releases/v8.5.0*`. The earlier 8.4.3 firmware downloads were corrected
in place from `9a13ea1`; those tags retain `dcc53bc`. See `PROGRESS.md` for
the verification record.

Build 822 remains the most recent owner-observed Chis image; corrected Build 928 is a
software-qualified release for all three SuperFW boards. The original Build 911 source
`0667532b` remains in Git history. SD and Lite have no physical qualification.

Release rules:

- Publish only when the owner requests it, after the full local and hosted
  checks for that lane pass and downloaded assets match local bytes.
- Release bodies use four ordered sections: **New features**, **New fixes**,
  **Summary of past features**, **Summary of past fixes**. Fold the immediately
  preceding release's new items into the next release's summaries. Do not repeat
  the version heading that GitHub already displays.
- Keep public notes user-focused: model compatibility, real warnings, credits
  and validation limits. Omit GitHub source-archive notices, raw development-file
  warnings, asset filenames/byte counts and checksums.
- Plugin-level changes are named with a link to that plugin's release on
  <https://github.com/voluptuary/pogo.gba/releases> (for example
  `[GBAtxt v1.0.2](https://github.com/voluptuary/pogo.gba/releases/tag/gbatxt-v1.0.2)`).
  Do not enumerate plugin fixes in release notes unless the fix was made in
  this repository's kernel-side code.
- Start release work only when the whole repository is in a clean, committed
  state, after the affected lanes' full verifiers pass. Refresh built-in
  plugins from their pinned upstream source, then verify each lane for
  regressions before publishing anything.
- Release refreshes are in place, never replacements: keep the release ID, tag
  and unrelated assets, replace only the intended binaries, and download and
  hash-verify each replacement. Update the notes instead of replacing them:
  append kernel-level changes in the appropriate sections, keep the built-in
  plugin versions listed in each body correct and current, and add a dated
  plugin-roll summary at the absolute bottom of the body. Keep only the most
  recent plugin-roll note; remove superseded roll notes (their text remains
  in Git history). Update the root
  `README.md` and every affected pointer and reference in the same change, and
  retitle the SuperFW release with its new build number.
- Never re-add release-note text the owner deleted: the live release body is
  authoritative for existing content. Fetch it before editing, append only new
  kernel changes or items the owner specifically requested, and never upload a
  whole canonical notes file over owner edits. Keep the canonical notes file in
  sync with the owner-edited body.
- Mark undocumented historical changes as undocumented. Never attribute later
  features to an older binary. SuperFW Build 769 is the owner-approved exception
  that uses a cumulative fork catalog instead of delta/past sections; its
  canonical notes and publication record document that choice.
- Use automatic GitHub source archives; never upload another source ZIP or
  recreate candidate folders.
- Every kernel release must include the tracked `release-assets/folder-art.zip`.
  Run `python3 scripts/prepare-folder-art.py release-assets/folder-art.zip --check`
  before upload, verify the downloaded asset, and preserve owner-added system
  icons. If the archive is missing, recover the exact asset from the latest
  published release or owner backup; never substitute a generated letter-only
  pack. Only `#`/`A–Z` Title images use centered, unscaled Box sprites on
  120x80 canvases; Box 80x80 images stay unchanged. Historical releases need no
  retroactive artwork change.
- Every kernel release must also attach a plugin bundle ZIP for each board or
  identical board group whose built-in player set leaves supported file types
  without a player. Boards with the same player set share one bundle and one
  attachment: SuperFW SD and Lite are always identical, so derive it once from
  either image and attach `superfw-plug-bundle-sd-lite.zip` only once. Derive
  the missing set from that board image's bundled asset directory, and lay the
  bundle out as `/SYSTEM/PLUG/<extension>.gba` with one alias per extension the
  loader probes (for example `ngp` and `ngc` for NGPGBA, `txt` and `md` for
  GBAtxt, and `jpg` through `bmp` for the image viewer). Build it from the same pinned plugin payloads as the
  release, so it changes whenever a board's bundle changes. Verify every
  extracted file's SHA-256 against its source, record the ZIP SHA-256 in the
  publication record, and attach it to the release. A board that already
  bundles every player gets no bundle. SuperFW's generator is
  `superfw/scripts/make-plug-bundle.py`.
- Before removing a superseded prerelease page, archive its body and asset
  metadata under `docs/history/releases/`. Keep git tags and stable DE release
  history. The owner requested normal releases for all four 8.4.2 lanes.
- BLUE uses a stock-size, firmware-free image with a full-image seal and requires
  the official BLUE kernel for FPGA updates.
- After publishing, query GitHub `/repos/voluptuary/dssmm/releases/latest`.
  `--latest=false` on creation is not proof. If DE must remain latest, set
  `make_latest: true` through the REST API and verify the endpoint again.
- Do not recreate the withdrawn SuperFW Build 640/Test 6 release or retag
  published history. Its tag and publication evidence are historical records.

## 7. Roadmap

Current priorities:

1. Preserve the validated 8.4.2 source/artifact checkpoint and prove fresh-clone
   reproducibility for all five project lanes and six SuperFW board variants when needed.
2. Continue SuperFW parity: settings persistence and layout, artwork/NOR
   carousel behavior, PCE icon/return polish, plugin exit paths, then SD/Lite
   behavior where hardware permits.
3. Keep Atari 2600 plugin development in <https://github.com/voluptuary/pogo.gba>.
   DSSMM retains only historical recipes/provenance; do not resume the engine
   here.
4. Recover RAM headroom before adding substantial UI features. Do not move
   byte-parsed settings into cartridge SDRAM or reduce settings capacity or the
   stack reserve.
5. Maintain the EZ-FLASH lanes, fix regressions with focused fixtures, and take
   physical qualification opportunities for supported hardware when available.
6. At release checkpoints, refresh only the affected project's input baseline,
   user-facing README links and canonical release notes.

Open risks: SuperFW EWRAM remains near its limit; BLUE/OMEGA are physically
untested; AIR has a package target and offline fixtures but lacks full DSSMM
parity and hardware qualification; SuperFW SD/Lite unqualified; NOR RTS awaits
a compatible runtime; previews/mGBA are not performance measurements.

## 8. Do not

- Do not recreate `main`/`ezfode` or re-add removed release pages.
- Do not publish test builds, source ZIPs, BIOS files or unvalidated binaries;
  production firmware follows §6.
- Do not claim hardware validation from a build, mock, emulator or CI run.
- Do not combine OMEGA-family and SuperFW drivers/protocols.
- Do not add a public repository ZIP or Artifacts containing one.
- Do not bypass failing checks, force-push, or rewrite published tags/assets.
- Do not undo a user's manual edit; preserve it and ask before changing it.
- Do not update the root logs for routine project work.
