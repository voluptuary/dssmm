# ezfblue cold-start handoff

Purpose: current state for the newer OMEGA DE B / BLUE lane. Read root
`AGENTS.md` and [`docs/AGENT-QUICKSTART.md`](../docs/AGENT-QUICKSTART.md) first;
this file replaces the pre-compaction chronological handoff.

## Current state

- Release: **8.4.2, normal release** (`v8.4.2-blue`, source `0667532b`); the tagged image passed local and hosted software gates.
- All downloaded release assets matched staged bytes; publication evidence: `docs/releases/v8.4.2-blue-publication.json`.
- Hardware: BLUE remains physically untested; the sealed image still needs updater verification.
- GB/GBC core: Merkin's Mix Satoru v0.99-rc1 (pogo.gba `ezflash` build)
  replaces the previous unvarianted build from the older Excalica base.

## Next actions

1. Obtain BLUE hardware coverage when the owner can test.
2. Preserve the sealed stock-size image and official-FPGA-update requirement.
3. Keep save/transfer/reset protocols separate from DE and Original OMEGA.

## Build and verify

```sh
make ezfblue
make verify-ezfblue
```

Output is log-first: the full transcript is in repository-root
`build/verify-ezfblue.log`; `DSSMM_VERBOSE=1` streams it.

## Evidence

- `docs/blue-sd-launch-validation.json` — SD-launch and native cases.
- `docs/native-menu-preview-validation.json` — menu preview captures.
- Root `docs/current-builds.md` — validated checkpoints.
- Pre-compaction journals:
  `docs/history/journal-pre-compaction-2026-11-26/`.
