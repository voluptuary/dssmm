# ezfair — experimental EZ-FLASH AIR lane

Read the root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this file and
`HANDOFF.md`. This project is based on EZ-FLASH AIR upstream commit
`ceab997cce40f87d99e03dd807818520c577b00a`. The lane has a DSSMM-themed package around the stock AIR renderer and is
not yet a DSSMM menu port at DE feature parity.

Keep AIR hardware code, drivers and protocol changes inside `ezfair/`. Do not
reuse another EZ-FLASH model's card protocol. Develop on branch `ezfair` and
merge to `dssmm` normally; synchronize `dssmm` back after integration.

Build and verify from the repository root with `make ezfair` and
`make verify-ezfair`. `make -C ezfair package` assembles an installable AIR
update from the payload and an `image.bin`. The default package generates the
DSSMM AIR skin on the pinned upstream asset base. The upstream Windows linker
and asset image are not committed. `AIR_UPSTREAM` selects a local pinned
base and `AIR_ASSETS` selects a finished image. The package verifies payload
layout and the pinned LX16/FPGA tail. See `docs/image-bin-framework.md` for the
editable image targets and preservation rules. Publishing
follows the normal root release gate: only when the owner requests it, after
the lane checks pass and downloaded assets match local bytes. Do not claim AIR
hardware compatibility.
The owner cannot test this lane on hardware; all current evidence is software-only.

The verifier builds an isolated `build-verify/ezairverify.gba` target without
cleaning or overwriting the normal ignored build outputs, then runs the AIR
host suite and an mGBA SD fixture. The host suite holds the generic checks that
also exist in the DE lane, where they apply to AIR: kernel size guard, FatFs
long names, save creation/load failure handling, launcher navigation and name
policy, IWRAM/EWRAM static placement, and preprocessed Cppcheck input. It also
checks the GBA header, the fixed-address ROM asset boundary, the linked EWRAM
limit, and the AIR FatFs path over a generated FAT32 image containing a
PogoShell plugin and an NES ROM. The mGBA fixture also verifies SD selection and Recents highlights in VRAM.
The SD browser cycles Off, Title and Box with SELECT and persists the choice
through AIR's existing settings writer. Legacy enabled settings read the
shared SD Title/Box key. The browser supports mirrored artwork and DSSMM
transparency. GBA files retain DSSMM and stock AIR
game-code fallbacks. Runtime themes, favourites, the carousel/NOR catalog,
third-party plugin execution and physical cartridge operation remain open.

The upstream Apache-2.0 license and component notices are in `LICENSE`,
`COPYING-GPL-2.0` and `CREDITS.md`. Preserve upstream notices and the required
origin/license/modification/date comment at the top of any externally sourced
file that is changed.
