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
- The source build emits `ezairkernel.gba`, not the complete AIR upgrade image.
  Upstream `image.bin` and `Link_kernel_image.exe` are intentionally omitted.
- `verify-air.sh` builds an isolated `build-verify/ezairverify.gba` target and
  checks its GBA header, EWRAM layout, and fixed-address ROM asset boundary.
  It preserves the normal output and does not establish hardware compatibility.

## Build and verify

```sh
make ezfair
make verify-ezfair
```

The verifier runs the host navigation fixture and compiles the GBA payload
with the repository devkitARM toolchain.
It does not package or qualify a cartridge update. Generated output remains
ignored in this project.

## Next parity checkpoint

Start with a renderer fixture for the AIR ten-row browser and then port the
DS-style list renderer into it. Stock AIR UI graphics and colours currently
live at fixed ROM addresses beginning at `0x08100000` (`source/ez_define.h`);
the standalone payload does not contain that asset segment. Only 3,444 bytes
remain above linked static EWRAM in the current build. Measure ROM and RAM
use when introducing the DSSMM assets, and preserve AIR's existing
storage and launch interfaces while adapting the renderer. Follow with
full-length name handling and mirrored artwork, then settings, Recents,
Favourites and plugin compatibility. Qualify save, reset, and NOR changes
separately against AIR's own interfaces.

## Licensing and provenance

See `CREDITS.md`, upstream `LICENSE`, and `COPYING-GPL-2.0`. Preserve upstream
licenses, copyright notices, and the pinned source history when adapting the
kernel.
