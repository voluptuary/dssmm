# ezfair cold-start handoff

## Current state

- Experimental lane and root project directory: `ezfair`; working branch:
  `ezfair`.
- The initial five-project `make verify-all` passed at source commit `263910e`;
  see `PROGRESS.md` for the shared-check evidence and exact limitations.
- Upstream: `https://github.com/ezflash-team/ezairkernel`,
  `ceab997cce40f87d99e03dd807818520c577b00a` (Apache-2.0).
- This is a buildable upstream starting point, not yet a DSSMM menu port.
- AIR hardware is unavailable to the owner; no physical qualification exists.
- The source build emits `ezairkernel.gba`, not the complete AIR upgrade image.
  Upstream `image.bin` and `Link_kernel_image.exe` are intentionally omitted.
- `verify-air.sh` validates standard GBA header structure and builds an
  isolated `build-verify/ezairverify.gba` target. It preserves the normal build
  output and does not establish bootability or hardware compatibility.

## Build and verify

```sh
make ezfair
make verify-ezfair
```

The verifier compiles the GBA payload with the repository devkitARM toolchain.
It does not package or qualify a cartridge update. Generated output remains
ignored in this project.

## Licensing and provenance

See `CREDITS.md`, upstream `LICENSE`, and `COPYING-GPL-2.0`. Preserve upstream
licenses, copyright notices, and the pinned source history when adapting the
kernel.
