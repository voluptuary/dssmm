# Current source and reproducible builds

A normal clone/fork contains all five kernel projects, build tools and native
mGBA fixture sources. Use the checked-in devcontainer; its feature lock and
Dockerfile pin the shared environment. Read [local-development.md](local-development.md)
for setup. No private BIOS, session scratch, ignored binaries or sibling
worktrees are required for builds. Release artwork inputs are separate from
kernel compilation.

```sh
make build-all
make superfw BOARD=lite
make superfw BOARD=chis
```

`build-all` builds the three OMEGA-family projects, the experimental AIR
upstream payload and SuperFW SD. The extra two commands build SuperFW Lite and
Chis. Outputs stay within the owning project. The 8.5.0 AIR release above is
published; the bare GBA payload is not an installable upgrade image, and new
package candidates remain local evidence until a release is explicitly
authorized.
Build numbers on current source follow the complete Git history; use a full
clone, not a shallow checkout, when reproducing SuperFW's recorded build number.

On 2026-11-29, a new full clone from GitHub checked out `v8.4.2` at
`0667532be999f6d0f43a8e01380b679989d6b074`. `make build-all`, followed
sequentially by `make superfw BOARD=lite` and `make superfw BOARD=chis`, passed
without private files or prior build outputs. All six resulting kernel images
(the BLUE image after sealing) matched the bytes downloaded from the four
published 8.4.2 releases. That earlier full-clone check reports SuperFW Build 911
and remains historical reproduction evidence. The SuperFW tag was later moved in
place, with owner authorization, to corrected source `4093e38` (Build 928); its
assets were replaced and downloaded byte-for-byte. The clean clone was build
verification; the full project and native/mGBA suites also passed at each source
in the integration worktree and hosted CI.

| Project | Validated checkpoint | Evidence |
| --- | --- | --- |
| DE Rev.A/B | 8.5.0 assets refreshed from `d9ac604f` (tag remains `b675fb7`) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0); full local/hosted lane checks and downloaded asset match; carousel repeat delay reduced to one-fifth; 2026-12-18 plugin roll (Satoru v1.13, GBAmp3 v1.0.9, GBAtxt v1.0.2, Image v1.0.4, NGPGBA v0.6.6, PCEAdvance v7.7.4, S8GBA v1.1.13; Atari 2600 v0.3.18) |
| Original OMEGA | 8.5.0 assets refreshed from `d9ac604f` (tag remains `b675fb7`) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-omega); full local/hosted lane checks and downloaded asset match; carousel repeat delay reduced to one-fifth; hardware untested |
| BLUE | 8.5.0 assets refreshed from `d9ac604f` (tag remains `b675fb7`) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-blue); sealed stock-size image; full local/hosted lane checks and downloaded asset match; carousel repeat delay reduced to one-fifth; hardware untested |
| AIR | 8.5.0 package refreshed from `d9ac604f` (tag remains `b675fb7`) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-air); prerelease; 2026-12-18 plugin roll (GBAtxt v1.0.2; NGPGBA unbundled); full AIR verifier and downloaded package match (`70519113`); hardware untested |
| SuperFW SD/Lite/Chis | 8.5.0 Build 2262, source `d9ac604f` (tag remains `b675fb7`) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-superfw); local all-board release verification and hosted checks passed; downloaded firmware hashes match; software-qualified, no board-specific physical qualification; SD/Lite unqualified |

To reproduce a checkpoint's exact build stamp, make a detached worktree at the
full source commit recorded in its JSON report and run the matching project
build there. Current default-branch builds include later documentation/harness
fixes and therefore can report a newer SuperFW build number. Baselines in
`projects.json` are release input references, not a requirement to revert current
source. Hardware-specific protocols remain isolated in their project folders.

Atari plugin development now lives at [pogo.gba](https://github.com/voluptuary/pogo.gba).
Historical DSSMM recipes remain in SuperFW; the owner authorized removing the
obsolete ZIP. They are not the latest emulator. The optional newer card-bus harness is not a
replacement for DSSMM's native launch/render tests or physical qualification.
