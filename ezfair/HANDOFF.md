# ezfair cold-start handoff

## Current state

- Experimental lane and root project directory: `ezfair`; working branch:
  `ezfair`.
- The initial five-project `make verify-all` passed at source commit `263910e`;
  see `PROGRESS.md` for the shared-check evidence and exact limitations.
- Upstream: `https://github.com/ezflash-team/ezairkernel`,
  `ceab997cce40f87d99e03dd807818520c577b00a` (Apache-2.0).
- The stock AIR browser now has DE-style Up/Down list wrapping and safer SD
  selection, directory changes, and thumbnail reads.
  It is not yet a DSSMM menu port.
- AIR hardware is unavailable to the owner; no physical qualification exists.
- The source build emits `ezairkernel.gba`; it is not the complete AIR upgrade image.
  `make -C ezfair package` combines it with the pinned upstream `image.bin` at
  the layout used by `Link_kernel_image.exe`; neither upstream file is committed.
  A package may be published only through the root release gate, after the
  owner asks for it and the lane checks pass.
- `verify-air.sh` builds an isolated `build-verify/ezairverify.gba` target,
  checks its GBA header, EWRAM layout and fixed-address ROM asset boundary, runs
  the AIR host suite (the generic DE checks that apply to AIR), and runs an
  mGBA fixture over a generated FAT32 SD image. It preserves the normal output,
  reads `build-mgba/air-sd-fixture.sav` only as SRAM trace evidence, and does
  not establish hardware compatibility.

## Build and verify

```sh
make ezfair
make verify-ezfair
make -C ezfair package AIR_ASSETS=/path/to/upstream/image.bin
```

`package` verifies the pinned asset size and SHA-256 before writing
`build-package/ezairkernel.bin`; omit `AIR_ASSETS` to download that exact asset
from the pinned upstream commit. The verifier runs the adapted host suite, then
compiles and checks the GBA payload, and mounts the generated FAT32 image in
mGBA to read a PogoShell plugin, an NES ROM and the synthetic GBA launch target.
The fixture does not execute third-party plugins. Generated output remains
ignored in this project.

## Next parity checkpoint

- Browser: selected-row highlight added for SD/NOR lists; DS-style renderer
  still needs a renderer fixture and custom/ported assets (stock UI assets
  live at fixed ROM 0x08100000 in the pinned upstream image segment).
- Features: compact Recents page added (10 entries, 128-byte paths, SD-backed
  `/SYSTEM/RECENT.TXT`, no large permanent EWRAM table beyond 1,280 bytes).
  Favourites, mirrored artwork, richer settings, and plugin compatibility
  remain.
- Verification: `verify-air.sh` now smoke-tests real package assembly when the
  pinned local upstream asset is available. Full host suite and mGBA fixture
  remain green.
- RAM: ~8,436 bytes free above linked static EWRAM (link-time bound; 4 KiB
  reserve remains required). ROM payload ~689 KB, below the 1 MiB asset
  boundary. Qualify save, reset, NOR and hardware behavior only on real AIR.

## Licensing and provenance

See `CREDITS.md`, upstream `LICENSE`, and `COPYING-GPL-2.0`. Preserve upstream
licenses, copyright notices, and the pinned source history when adapting the
kernel.
