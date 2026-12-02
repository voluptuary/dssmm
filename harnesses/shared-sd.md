# Offline SD virtualization and historical shared-image runner

Run `python3 harnesses/run.py` for the supported offline SD and storage test
path. It runs each lane's own verifier, which exercises that card's
project-specific storage shims, filesystem fixtures, loaders, and save paths.
The EZ-FLASH OMEGA-family and SuperCard protocols remain separate; this harness
does not combine or substitute their bus models.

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
