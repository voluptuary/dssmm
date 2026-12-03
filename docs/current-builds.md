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
Chis. Outputs stay within the owning project. No AIR release has been
published; the bare GBA payload is not an installable upgrade image, and the
optional `make -C ezfair package` candidate remains local evidence until a
release is explicitly authorized.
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
| DE Rev.A/B | 8.4.3, source `dcc53bc` | Full local/hosted verification and downloaded asset match |
| Original OMEGA | 8.4.3, source `dcc53bc` | Full local/hosted verification and downloaded asset match; hardware untested |
| BLUE | 8.4.3, source `dcc53bc` | Sealed stock-size image, full local/hosted verification and downloaded asset match; hardware untested |
| AIR | No release | Experimental upstream build baseline; no DSSMM menu port, published upgrade image or hardware qualification; local package layout and mGBA SD fixture are software evidence only |
| SuperFW SD/Lite/Chis | 8.4.3 Build 1096, firmware source `5335137`; tag remains `dcc53bc` | Local all-board verification passed at source `5335137`; hosted runs `47025607835`/`47026994134`/`47028481773` passed; downloaded firmware hashes match; owner reports the Recents save issue fixed, but board/save settings/test sequence were not recorded; only earlier Build 822 has board-identified Chis observations; SD/Lite unqualified; 8.4.2 Build 928 `4093e38` is historical |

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
