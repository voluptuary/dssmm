# Shared layout and hardware isolation

All six branches (`dssmm`, `ezfomegade`, `ezfomega`, `ezfblue`, `ezfair`,
`superfw`) track the same combined repository layout. There are five independent
projects at root:

| Directory | Hardware | Project-local verifier |
| --- | --- | --- |
| ezfomegade/ | Definitive Edition Rev. A/B | scripts/verify-ezfomegade.sh |
| ezfomega/ | Original OMEGA | scripts/verify-omega-port.sh |
| ezfblue/ | Newer Definitive Edition B / BLUE | scripts/verify-blue-port.sh |
| ezfair/ | EZ-FLASH AIR (experimental upstream baseline) | ezfair/scripts/verify-air.sh |
| superfw/ | SuperCard GBA flash carts (upstream SD, Lite and SuperChis variants) | superfw/scripts/verify.sh |

Source, assets, hardware protocols, settings, tools, tests and platform journals
belong to their own project. Root holds only universal infrastructure and shared
records. BLUE retains its private vendor targets/blue linker/resource subproject.
All projects remain visible in GitHub's tree on every branch. A hardware branch
is a development lane; it does not delete the other projects from Git.

## Focus a working tree

In the hardware branch's own worktree:

```sh
git sparse-checkout set --cone .devcontainer .github docs harnesses scripts tests third_party ezfair
make ezfair
make verify-ezfair
```

For another lane, substitute its project directory and build command. The AIR
output is only an upstream GBA payload, not a complete installable upgrade
image.

```sh
git sparse-checkout set --cone .devcontainer .github docs harnesses scripts tests third_party ezfomega
make ezfomega
make verify-ezfomega
```

For SuperCard use `superfw` and `make superfw BOARD=sd|lite|chis`. Sparse
checkout is local to the worktree and leaves all hidden files tracked. Root files stay visible; common
CI, environment, harnesses, scripts, tests, docs and vendored third-party sources
are included explicitly. Use
`git sparse-checkout disable` to restore all five projects. The full dssmm
workspace remains unchanged when another worktree is focused.

`make build-all` and `make verify-all` operate on projects present in that working
view; complete checkouts select all five. Layout checks distinguish real sparse
index entries from accidentally deleted projects. Builds never borrow another
project's source or assets. Pages composition requires a complete checkout.

## Development environment

For a fresh local Ubuntu/Docker/VS Code setup and crash recovery, see
[local development](local-development.md).

Use the universal root devcontainer or an equivalent devkitPro installation
with devkitARM, GBA rules, libgba, Maxmod and Make. Verifiers also need a host C
compiler, Python3/Unicorn and Node. Root make commands dispatch to the private
project with its correct flags (including Original OMEGA's omega-port target).
SuperFW is the GPL-licensed upstream project pinned in superfw/docs/UPSTREAM.md;
use `make superfw BOARD=sd|lite|chis` and `make verify-superfw`.
Generated theme headers are checked in; when changing theme bitmaps, regenerate
them using the owning project's Grit tools from that project directory.
CI is path-scoped: a change confined to one project folder verifies that kernel
alone. Only shared build inputs (`Makefile`, `.devcontainer/`, `projects.json`,
`scripts/project.py`) verify all five projects. Docs, CI policy/workflow scripts
and tests change no firmware bytes, so they run shared checks without a firmware
build; manual dispatch is an explicit full sweep. User-facing README files
describe hardware and features, not the branch/build workflow.

## Merging

Develop inside the hardware branch's own directory. Submit its normal PR into
dssmm or merge it locally with ordinary Git merge. The PR scope check compares
changes since the merge base, includes deletions and both sides of renames, and
rejects hardware PRs that touch another project or root infrastructure. Feature
PRs into a hardware lane have the same directory restriction; direct hardware
pushes are checked for their unintegrated changes relative to origin/dssmm. dssmm PRs
verify changed project directories, or all kernels only when a shared build
input changed. Merge dssmm back into hardware branches to synchronize the
integrated tree; those integration syncs are allowed. Use merge
commits for these long-lived lane PRs rather than squash/rebase merging, so Git
retains their shared ancestry for later merges. Keep hardware branches after PRs.

Shared root changes belong on dssmm or a shared feature branch. Keep routine
platform progress in that project's HANDOFF/PROGRESS files, not the root logs.
This prevents routine project edits from competing for the same shared files.
Direct hardware-to-other-hardware PRs are rejected; integrate through dssmm.
No workflow automatically pushes, merges or publishes a kernel. CI has read-only
contents permission and does not persist checkout credentials. Pages deployment
is manual and restricted to dssmm.

The common tracked baseline and ancestry remove the old layout conflicts: an
ordinary target-only merge preserves other project directories, including in a
sparse checkout. Same-file edits can still conflict, and arbitrary deletion or
cross-platform driver changes are not made safe by directory names. Required
server-side enforcement still depends on repository branch protection settings.

## Transition and evidence

Before conversion, nonjournal project files on the hardware branches were
verified equal to the combined versions. Exact prior branch root/project logs,
instructions, manifests and variant CI records are preserved under the three
EZ-FLASH projects' `docs/history/pre-shared-tree/` directories. SuperFW's earlier
journal is under `superfw/docs/history/journal-pre-compaction-2026-11-26/`. The
old registry is retained in root `docs/history/pre-shared-tree/projects.json`. A
one-time ancestry bridge records those already-imported historical heads; it is
not an ongoing merge policy.
Future merges use normal Git behavior, without ours/theirs merge drivers.

The common live projects.json registry records kernel-input baselines rather
than freezing project documentation. `python3 scripts/check-snapshots.py` compares
those source/assets/build/test inputs. Live project docs and journals can evolve
normally without requiring an unrelated registry edit for each hardware change.
Feature changes may differ from those release baselines; the comparison is not
a merge gate. Update baseline references on trunk at validated release
checkpoints. Earlier snapshot/CI/binary reports remain historical evidence; current transition
results are recorded in HANDOFF/PROGRESS and the shared-tree verification report.

Run `python3 tests/test-project-isolation.py` and
`python3 tests/test-project-merges.py`. The latter uses real repositories and
worktree-local sparse checkout, performs ordinary independent hardware merges
and reverse integration syncs, checks other project trees remain intact and
rejects a cross-project rename. Actual-repository merge rehearsals are recorded
separately from these small fixtures.

Published releases/tags/assets stay unchanged by project-architecture work. The
current 8.4.2 normal releases are DE stable/latest, Original OMEGA and BLUE
hardware-untested, and SuperFW Build 928 software-qualified in place. DE, OMEGA
and BLUE share source `0667532b`; the current SuperFW tag points at corrected
source `4093e38`. Only earlier SuperFW Build 822 has owner Chis observations.
Existing flash/SD atomicity, chip timing, parser and runtime-stack limits remain
in private audit reports. Repository architecture does not add physical
qualification.

SuperFW's imported upstream subtree retains its own GPL-3.0-or-later license,
component notices, tools and tests. It is not shared with or built through the
OMEGA-family project sources. Local import or compilation does not establish
physical SuperCard compatibility; see its project journals for validation status.

The shared tool registry explicitly includes record-menu-preview.py and
assemble-menu-previews.py for documentation capture/encoding. They accept native
fixture ROMs/images as inputs and contain no cartridge protocols. Project-specific
fixture source, mock storage and renderer adapters remain in their owning directory.
