# ezfomega cold-start handoff

Purpose: current state for the Original EZ-FLASH OMEGA lane. Read root
`AGENTS.md` and [`docs/AGENT-QUICKSTART.md`](../docs/AGENT-QUICKSTART.md) first;
this file replaces the pre-compaction chronological handoff.

## Current state

- Release: **8.4.2, normal release** (`v8.4.2-omega`, source `0667532b`); the tagged image passed local and hosted software gates.
- All downloaded release assets matched staged bytes; publication evidence: `docs/releases/v8.4.2-omega-publication.json`.
- Hardware: Original OMEGA remains physically untested.

## Next actions

1. Obtain Original OMEGA hardware coverage when the owner can test.
2. Keep launch/path behavior aligned with DE without copying its driver.
3. Add focused fixtures for any regression; do not claim hardware results.

## Build and verify

```sh
make ezfomega
make verify-ezfomega
```

Output is log-first: the full transcript is in repository-root
`build/verify-ezfomega.log`; `DSSMM_VERBOSE=1` streams it.

## Evidence

- `docs/sd-launch-validation.json` — SD-launch and native cases.
- `docs/native-menu-preview-validation.json` — menu preview captures.
- Root `docs/current-builds.md` — validated checkpoints.
- Pre-compaction journals:
  `docs/history/journal-pre-compaction-2026-11-26/`.
