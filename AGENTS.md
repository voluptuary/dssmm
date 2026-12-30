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

- Reuse evidence and read only relevant files. A build, interrupted job or
  emulator run is not hardware qualification; lost logs require a rerun. Skip
  expensive kernel verification for docs-only changes.
- **Long-running jobs:** Prefer bounded foreground commands. If backgrounding,
  run one at a time, record job/container IDs, confirm the real test process is
  alive, and wait for that job's result. Stop only resources you started. Inspect
  older containers and mounts first; stopped devcontainers may hold state. Never
  use broad Docker prune commands or remove unowned containers/volumes.
- **Closest-hardware verification:** Use the strongest available lane harness:
  linked production kernel with stock mGBA/FatFs fixtures and real entry points,
  linked loader under Unicorn ARM replay, then the lane verifier. Host checks
  complement these or cover documented gaps only. Keep mocks at documented
  seams, use pinned emulator settings, and record what the closest harness
  proves and cannot prove. A weaker pass never replaces a closer check.
- **Immutable hardware floor:** ARM7TDMI 16.78 MHz, 256 KiB EWRAM + 32 KiB IWRAM
  including stacks/heaps/statics, stock WAITCNT, 240×160, and 14 MiB plugin ROM
  aperture (`0x08000000`–`0x08E00000`). `tests/test-hardware-budgets.py` enforces
  lane size/headroom/artifact caps and no-speedup lint through `make check-agent`;
  timing uses emulated frames, never turbo, frameskip or wall-clock sleeps. Do
  not ship a feature that misses the floor or recorded RAM headroom.
- Work only in the owning project; root changes are universal environment,
  build, CI, policy, docs or licensing. Verify only changed lanes. The shared
  build inputs requiring all five are `Makefile`, `.devcontainer/`,
  `projects.json` and `scripts/project.py`; docs/policy/tests use shared checks.
  Full sweeps are explicit (`make verify-all` or manual CI dispatch).
- Prefer the smallest correct change. Do not refactor unrelated code, reformat
  vendor files, or "fix" pre-existing warnings opportunistically.
- Never copy or symlink one card's driver/protocol into another project without
  explicit review. Card save, transfer, flash and reset protocols are separate.
- Third-party PogoShell plugins share one path and launch-ABI compatibility
  contract across all four kernels; keep their common SD-card fixture protocol
  neutral. Keep card-specific services separate; plugins that depend on those
  services may need lane-specific adaptation. The built-in GB/GBC runner is
  the exception and may be adapted per lane rather than treated as a portable
  third-party plugin.
- Preserve user edits, credits, tags, release assets, journals and ignored
  caches. Never delete history or undo, overwrite, rebase away, reset or
  force-push over a manual edit. If it conflicts, work around it or ask first.
- Third-party modifications: any vendored or externally sourced file that is
  modified in this repository must begin with a clear comment identifying the
  original project, original license, the DSSMM modification, and the date of
  change. Resolve unclear licensing before importing a component.
  Keep component licenses, copyright notices, and attribution records
  updated whenever third-party code or assets are imported or updated.
- External imports: retain upstream history where practical, record URL/commit,
  credits and licenses, and explain missing history. Build dependencies belong
  in root `third_party/`, not submodules/nested checkouts; builds use checked-in
  sources offline. Lane upstream kernels stay in their project. Commit all
  dependency inputs and verify an offline build before integration.
- Do not add a GBA BIOS image, commercial ROM, emulator state or source archive
  to the repository or releases. Never commit generated firmware binaries;
  production firmware may be published only under §6.
- Do not invent features, versions, hardware results or release dates.
- Record the actual test/result and exact continuation point at each checkpoint.
- Keep links and `docs/pointers.json` current when paths/headings move; run
  `make check-doc-pointers`. Use `scripts/agent-flow.py` for safe commit/push
  flow; it rejects dirty trees, wrong branches, off-target paths and behind
  remotes.

Definition of done for an implementation change: the owning project builds, its
documented verifier passes, new behavior has focused tests, no other project is
touched, evidence is recorded in the project, and the change is integrated
through the normal merge flow. Documentation-only changes need only their
relevant checks.

**Re-verification:** Rerun a kernel verifier only when kernel inputs changed
since the last pass at the same source commit. If `scripts/check-snapshots.py`
is clean and only docs, policy, tests or verifier scripts changed, the previous
kernel pass still counts. Validate changed tests/verifiers as appropriate.

**Current state vs history:** Keep `AGENTS.md`, `README.md`, `HANDOFF.md`,
quickstart, current-builds, releases index, pointers, lane AGENTS/HANDOFF and
current publication records accurate. Preserve history: PROGRESS, dated
HANDOFF entries, `docs/history/`, older releases/publication records, test
releases and retained-version notes. Stale means a wrong current pointer, not
an old historical version. On release changes, update current pointers and
`docs/pointers.json`; a doc-only pointer update does not stale kernel evidence.

**Test naming:** Same behavior uses the same `test-NAME` across DE/OMEGA/BLUE/
SuperFW (`<project>/scripts/test-NAME.{sh,py}`). Prefix hardware-specific tests
with the lane; name them for behavior, not renderer, unless the renderer differs.
On renames, update pointers, verifiers, host suite, project docs and
`make check-agent`; run `make check-doc-pointers` and
`python3 tests/test-project-isolation.py`.

## 3. One tracked layout, separate hardware ownership

All six branches track the same complete tree: root plus all five project
directories. Branches are development lanes, not partial layouts. Never remove
other projects to focus a branch; on a hardware lane, edit only its project and
its own agent journals. Use worktree-local sparse checkout to hide unrelated
projects; see `docs/isolation.md`. Never hand-delete tracked directories.

Root journals cover shared architecture/integration only. Routine lane work
updates that lane's journals. Preserve all history, including the EZ pre-shared
records in `*/docs/history/pre-shared-tree/` and SuperFW's journal archive.

SuperFW is an independent GPL fork from
`dabbf4909f85e556f7a12972cc8a7b94fc54ac51`; see `superfw/docs/UPSTREAM.md`.
Builds do not prove physical SuperCard compatibility. Keep root `README.md`
user-facing: distinguish the OMEGA family from SuperFW, preserve OMEGA/BLUE
hardware-untested warnings, and credit the DS Style fork lineage accurately.

## 4. Merge and integration workflow

Develop on the matching hardware branch, then merge it to `dssmm` normally.
Use merge commits for long-lived lane PRs; never squash/rebase them. Sync
`dssmm` back by merge or fast-forward, never reset/force-push. Root changes
belong on `dssmm` or a shared branch, not in a hardware-to-integration PR.
Route hardware integration through `dssmm`; resolve same-file conflicts
explicitly and never bypass checks or install blanket ours/theirs drivers.

CI is read-only; Pages publication is manual from `dssmm`. `projects.json`
baselines support `check-snapshots.py` but are not frozen or a merge gate;
refresh them on `dssmm` only at validated release checkpoints.

## 5. Build and verify

Use the universal devcontainer. Commands and evidence steps are in
`docs/AGENT-QUICKSTART.md`; the safe integration path is in
`docs/AGENT-WORKFLOW.md`. CI is path-scoped: lane changes select that lane;
docs/tests/policy use shared checks; only `Makefile`, `.devcontainer/`,
`projects.json` and `scripts/project.py` select all five. Use `verify-all` only
for those shared build inputs or an explicit release sweep.

Build SuperFW boards sequentially when invoking them directly. A clean
`verify-superfw` isolates SD/Lite and builds Chis in the checkout; dirty or
mismatched trees fall back to sequential builds. Build numbers require full Git
history. Generated binaries/build directories are disposable. For shared-layout
changes run isolation/merge checks; for release-input changes run
`python3 scripts/check-snapshots.py`.

## 6. Release policy

Verify live release state on GitHub; `docs/current-builds.md` and
`docs/releases/README.md` are the current index and procedure. Publish only on
owner request, from a clean committed tree, after the affected lane's full
verifier and hosted checks pass; download and compare every uploaded asset.
Current SuperFW release: `v8.5.0-superfw`, Build 2565 (2026-12-29 refresh), tag `b675fb7`;
corrected 8.4.3 assets retain `dcc53bc`.
Follow the release guide for note format, plugin links and in-place refreshes.
The live body is authoritative: never restore owner-deleted text, and preserve
the release ID, tag and unrelated assets.

The release guide also covers required folder art and player bundles, BLUE's
sealed image, prerelease archival and verification of GitHub's `latest` release.
Use GitHub's automatic source archives; never upload another source ZIP or
candidate folder. Never recreate withdrawn SuperFW Build 640/Test 6 or retag
published history.

## 7. Roadmap

Lane priorities are in the project handoffs. Shared priorities: preserve
validated reproducibility, keep Atari 2600 engine work in
<https://github.com/voluptuary/pogo.gba>, and maintain the hardware floor.
SuperFW EWRAM is near its limit; OMEGA/BLUE and AIR remain physically untested;
SuperFW SD/Lite are unqualified; NOR RTS awaits a compatible runtime. Emulator
previews are not performance measurements.

## 8. Do not

- Never recreate retired branches, withdrawn releases or published history.
- Never publish test/unvalidated binaries, BIOS files or source ZIPs/public
  repository artifacts; do not claim hardware validation from software evidence.
- Never combine OMEGA-family and SuperFW protocols, bypass checks, or
  force-push/rewrite published assets.
- Preserve manual edits. Keep routine lane work in that lane's journals.
