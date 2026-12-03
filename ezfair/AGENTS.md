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
update from the payload and the pinned upstream `image.bin`; the upstream
Windows linker and asset image are not committed. The package target verifies
the exact upstream asset size and SHA-256, or downloads it from the pinned
commit. Do not publish the package or claim AIR hardware compatibility. The
owner cannot test this lane on hardware; all current evidence is software-only.

The verifier tests browser navigation, builds an isolated
`build-verify/ezairverify.gba` target without cleaning or overwriting the
normal ignored build outputs, and runs an mGBA SD fixture. It checks the GBA
header, the fixed-address ROM asset boundary, the linked EWRAM limit, and the
AIR FatFs path over a generated FAT32 image containing a PogoShell plugin and
an NES ROM. It does not prove that the payload boots on a card, that third-party
plugins execute, or that physical AIR hardware works.

The upstream Apache-2.0 license and component notices are in `LICENSE`,
`COPYING-GPL-2.0` and `CREDITS.md`. Preserve upstream notices and the required
origin/license/modification/date comment at the top of any externally sourced
file that is changed.
