# ezfair — experimental EZ-FLASH AIR lane

Read the root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this file and
`HANDOFF.md`. This project is based on EZ-FLASH AIR upstream commit
`ceab997cce40f87d99e03dd807818520c577b00a`. Browser parity work has begun
on the stock AIR interface; this is not yet a DSSMM menu port.

Keep AIR hardware code, drivers and protocol changes inside `ezfair/`. Do not
reuse another EZ-FLASH model's card protocol. Develop on branch `ezfair` and
merge to `dssmm` normally; synchronize `dssmm` back after integration.

Build and verify from the repository root with `make ezfair` and
`make verify-ezfair`. `make -C ezfair package` assembles an installable AIR
update from the payload and an `image.bin`; the upstream Windows linker and
asset image are not committed. The package verifies payload layout and the
pinned LX16/FPGA tail, so custom UI assets are allowed when that tail is
unchanged. `make -C ezfair image-extract/image-build/image-verify` provide a
repeatable framework for editing UI regions while preserving the LX16 tail;
`AIR_ASSETS` or `--fetch` supplies the pinned upstream base. Publishing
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
PogoShell plugin and an NES ROM. It does not prove that the payload boots on a
card, that third-party plugins execute, or that physical AIR hardware works.
DE-only features (carousel/NOR catalog, themes, artwork, PSRAM, favourites and
Recents) have no AIR implementation and therefore no AIR equivalent test.

The upstream Apache-2.0 license and component notices are in `LICENSE`,
`COPYING-GPL-2.0` and `CREDITS.md`. Preserve upstream notices and the required
origin/license/modification/date comment at the top of any externally sourced
file that is changed.
