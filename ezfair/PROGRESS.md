# ezfair progress log

## 2026-12-03 — Establish EZ-FLASH AIR lane

- Added the initial `ezfair` project from EZ-FLASH AIR upstream commit
  `ceab997cce40f87d99e03dd807818520c577b00a`, retaining its Apache-2.0 license
  and recording bundled component provenance.
- Added Linux build dispatch and a case-sensitive-filesystem shim. The current
  stage builds only the GBA kernel payload; DSSMM UI work and hardware
  qualification remain open.
