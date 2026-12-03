# ezfair — experimental EZ-FLASH AIR lane

Read the root `AGENTS.md` and `docs/AGENT-QUICKSTART.md`, then this file and
`HANDOFF.md`. This project is based on EZ-FLASH AIR upstream commit
`ceab997cce40f87d99e03dd807818520c577b00a`. Browser parity work has begun
on the stock AIR interface; this is not yet a DSSMM menu port.

Keep AIR hardware code, drivers and protocol changes inside `ezfair/`. Do not
reuse another EZ-FLASH model's card protocol. Develop on branch `ezfair` and
merge to `dssmm` normally; synchronize `dssmm` back after integration.

Build and verify from the repository root with `make ezfair` and
`make verify-ezfair`. This builds the GBA payload only. The Windows
linker and upstream `image.bin` are deliberately not included, so the output is
not an installable AIR upgrade package. Do not publish it or claim AIR hardware
compatibility. The owner cannot test this lane on hardware; all current evidence
is software-only.

The verifier tests browser navigation and the payload-header checker and builds an isolated
`build-verify/ezairverify.gba` target without cleaning or overwriting the
normal ignored build outputs. It checks the GBA branch target, fixed header byte
and checksum; it does not prove that the payload boots or that the omitted AIR
package is usable.

The upstream Apache-2.0 license and component notices are in `LICENSE`,
`COPYING-GPL-2.0` and `CREDITS.md`. Preserve upstream notices and the required
origin/license/modification/date comment at the top of any externally sourced
file that is changed.
