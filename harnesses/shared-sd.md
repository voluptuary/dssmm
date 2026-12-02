# Offline SD virtualization and historical shared-image runner

Run `python3 harnesses/run.py` for the supported offline SD and storage test
path. It runs each lane's own verifier, which exercises that card's
project-specific storage shims, filesystem fixtures, loaders, and save paths.
The EZ-FLASH OMEGA-family and SuperCard protocols remain separate; this harness
does not combine or substitute their bus models.

`harnesses/fixtures/shared-card.json` defines one synthetic FAT32 card image.
The shared PogoShell conformance check builds that image offline, confirms its
files through mtools, and feeds the same sectors to each kernel's own FatFs
implementation through a host disk shim. It then invokes each production
plugin resolver against that mounted image and compares the production
PogoShell argument builders with the shared ABI vector. These checks cover
portable external PogoShell lookup and launch arguments; they do not execute
arbitrary third-party plugin code or emulate the physical SD bus. Fixture
payload bytes are generated locally, so the clean-clone test does not require
plugin files from a separate repository. Plugins that directly use card-specific
services remain outside this portable loader/ABI contract.

The built-in GB/GBC runner is the explicit exception to cross-lane plugin
uniformity. Each kernel may adapt its built-in core for its cartridge, and its
existing lane-specific verifier remains responsible for that core. The common
card/ABI check does not treat the built-in GB/GBC runner as an external plugin.

The previous six-profile raw-image runner was removed from the supported path:
it required external mGBA runner executables from `pogo.gba`, plus a separately
prepared SD image. Those inputs were not part of a fresh DSSMM clone and could
not meet the offline setup requirement. Historical validation evidence remains
in `docs/shared-sd-validation.json`.

The legacy `scripts/verify-shared-sd-image.sh` path remains as a compatibility
entry point: with no arguments it runs the offline harness; old external image
arguments are rejected with a migration message.

The local tests use generated or checked-in synthetic fixtures and do not
qualify real card timing, physical SD behavior, power-cycle persistence, or
hardware compatibility. Headless emulator runs validate only the software
paths they execute.
